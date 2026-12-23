#include "Rendering/DrawListRenderer.h"

#include "Rendering/BlendState.h"
#include "Kit/Gpu/Gpu.h"
#include "Kit/Gpu/GpuCommon.h"
#include "Kit/Gpu/RenderPass.h"
#include "Rendering/DisplayRects.h"
#include "Rendering/VramTexture.h"
#include "ScreenDrawListMainPS.h"
#include "ScreenDrawListMainVS.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace Weltall::Sdl
{
	namespace
	{
		/** The vertex shader's uniforms (ScreenDrawList.hlsl's FVertexParameters). */
		struct FVertexParameters
		{
			float ScreenRect[4] = {};
			float ScreenSize[2] = {};
			float TargetSize[2] = {};
		};

		/** The pixel shader's uniforms (its FPixelParameters), padded to the 16 bytes uniform buffers are counted in. */
		struct FPixelParameters
		{
			float ScreenRect[4] = {};
			float ScreenSize[2] = {};
			uint32 DrawPass = 0;
			float ColorScale = 1.0f;
			float OutputAlpha = 1.0f;
			uint32 AddsColor = 0;
			uint32 GlyphScale = 0;
			FReplacementParameters Replacements;
			uint32 Padding[2] = {};
		};
		static_assert(sizeof(FPixelParameters) == 64);

		/** The textures the pixel shader has of its own, before the replacements'. */
		constexpr std::size_t OwnTextures = 3;

		constexpr EBlendState BlendStates[] = {EBlendState::Replace, EBlendState::Average, EBlendState::Subtract, EBlendState::Add};
		static_assert(static_cast<std::size_t>(EDrawListBlend::Average) == 1 && static_cast<std::size_t>(EDrawListBlend::Subtract) == 2
			&& static_cast<std::size_t>(EDrawListBlend::Add) == 3);
	}

	std::unique_ptr<FDrawListRenderer> FDrawListRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, const SdlKit::FGpuCommon& Common)
	{
		SdlKit::FShaderBindings VertexBindings;
		VertexBindings.UniformBuffers = 1;
		SdlKit::FShaderBindings PixelBindings;
		PixelBindings.Samplers = static_cast<uint32>(OwnTextures + FReplacementTextures::Count);
		PixelBindings.UniformBuffers = 1;
		const SdlKit::FGpuShader VertexShader(Device, SdlKit::CreateShader(Device, {ScreenDrawListMainVSSpirv, ScreenDrawListMainVSMsl, "MainVS"},
			SDL_GPU_SHADERSTAGE_VERTEX, VertexBindings));
		const SdlKit::FGpuShader PixelShader(Device, SdlKit::CreateShader(Device, {ScreenDrawListMainPSSpirv, ScreenDrawListMainPSMsl, "MainPS"},
			SDL_GPU_SHADERSTAGE_FRAGMENT, PixelBindings));
		if (!VertexShader || !PixelShader)
		{
			return nullptr;
		}

		const SDL_GPUVertexBufferDescription Buffer{0, sizeof(FDrawListVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
		const SDL_GPUVertexAttribute Attributes[] = {
			{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(FDrawListVertex, X)},
			{1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(FDrawListVertex, U)},
			{2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(FDrawListVertex, R)},
			{3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(FDrawListVertex, ClipLeft)},
			{4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT4, offsetof(FDrawListVertex, Texture)},
		};
		std::unique_ptr<FDrawListRenderer> Renderer(new FDrawListRenderer());
		Renderer->Device = Device;
		Renderer->Common = &Common;
		for (std::size_t Blend = 0; Blend < Renderer->Pipelines.size(); ++Blend)
		{
			SDL_GPUColorTargetDescription Target{};
			Target.format = TargetFormat;
			Target.blend_state = BlendState(BlendStates[Blend]);
			SDL_GPUGraphicsPipelineCreateInfo Info{};
			Info.vertex_shader = VertexShader.Get();
			Info.fragment_shader = PixelShader.Get();
			Info.vertex_input_state.vertex_buffer_descriptions = &Buffer;
			Info.vertex_input_state.num_vertex_buffers = 1;
			Info.vertex_input_state.vertex_attributes = Attributes;
			Info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(std::size(Attributes));
			Info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
			Info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
			Info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
			Info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
			Info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
			Info.target_info.color_target_descriptions = &Target;
			Info.target_info.num_color_targets = 1;
			Renderer->Pipelines[Blend] = SdlKit::FGpuPipeline(Device, SDL_CreateGPUGraphicsPipeline(Device, &Info));
			if (!Renderer->Pipelines[Blend])
			{
				return nullptr;
			}
		}
		return Renderer;
	}

	void FDrawListRenderer::BeginFrame()
	{
		FrameVertices.clear();
	}

	FDrawListRenderer::FPrepared FDrawListRenderer::Prepare(const FDrawListFrame& Frame, const FDrawListTarget& Target, const FVramTexture& Vram)
	{
		BuildDrawListBatch(Frame, Target, Batch);
		FPrepared Prepared{static_cast<uint32>(FrameVertices.size()), Batch.Runs, Target, &Vram};
		FrameVertices.insert(FrameVertices.end(), Batch.Vertices.begin(), Batch.Vertices.end());
		return Prepared;
	}

	void FDrawListRenderer::Upload(SDL_GPUCopyPass* Copy)
	{
		if (!FrameVertices.empty())
		{
			Vertices.Send(Device, Copy, std::as_bytes(std::span(FrameVertices)));
		}
	}

	void FDrawListRenderer::Draw(const SdlKit::FRenderPass& Pass, const FPrepared& Prepared) const
	{
		const FDisplayRect Rows = DrawListRows(Prepared.Target);
		if (Prepared.Runs.empty() || Prepared.Vram == nullptr || Prepared.Vram->Units() == nullptr || Vertices.Get() == nullptr)
		{
			return;
		}
		// As on a television, nothing shows above or below the screen's rows; a fill wider than the screen still reaches across.
		if (!Pass.SetArea(ToSdl(Rows)))
		{
			return;
		}
		const FDrawListTarget& Target = Prepared.Target;
		const FDisplayRect& Screen = Target.ScreenRect;
		FVertexParameters VertexParameters;
		FPixelParameters PixelParameters;
		const float ScreenRect[4] = {static_cast<float>(Screen.X), static_cast<float>(Screen.Y), static_cast<float>(Screen.Width), static_cast<float>(Screen.Height)};
		const float ScreenSize[2] = {static_cast<float>(Target.Screen.Width), static_cast<float>(Target.Screen.Height)};
		std::copy(std::begin(ScreenRect), std::end(ScreenRect), VertexParameters.ScreenRect);
		std::copy(std::begin(ScreenRect), std::end(ScreenRect), PixelParameters.ScreenRect);
		std::copy(std::begin(ScreenSize), std::end(ScreenSize), VertexParameters.ScreenSize);
		std::copy(std::begin(ScreenSize), std::end(ScreenSize), PixelParameters.ScreenSize);
		VertexParameters.TargetSize[0] = static_cast<float>(Target.Width);
		VertexParameters.TargetSize[1] = static_cast<float>(Target.Height);
		SDL_PushGPUVertexUniformData(Pass.Commands(), 0, &VertexParameters, sizeof(VertexParameters));

		const SDL_GPUBufferBinding VertexBinding{Vertices.Get(), 0};
		const FVramTexture::FGlyphs Glyphs = Prepared.Vram->Glyphs();
		const SDL_GPUTextureSamplerBinding Textures[OwnTextures] = {
			Common->ReadNearest(Prepared.Vram->Units()),
			Common->ReadNearest(Glyphs.Scale != 0 ? Glyphs.Marks : Prepared.Vram->Units()),
			Common->ReadLinear(Glyphs.Scale != 0 ? Glyphs.Sheet : Common->Clear()),
		};
		const auto Replacements = Prepared.Vram->Replacements().Bindings(*Common, Prepared.Vram->Units());
		PixelParameters.GlyphScale = Glyphs.Scale;
		PixelParameters.Replacements = Prepared.Vram->Replacements().Parameters();
		SDL_GPUGraphicsPipeline* Bound = nullptr;
		for (const FDrawListRun& Run : Prepared.Runs)
		{
			EDrawListBlend Blend = BlendOf(Run);
			if (Glyphs.Scale != 0 && Blend == EDrawListBlend::Replace)
			{
				// Over what is there by as much as a letter covers the pixel; what is no letter covers it whole.
				Blend = EDrawListBlend::Average;
			}
			SDL_GPUGraphicsPipeline* Pipeline = Pipelines[static_cast<std::size_t>(Blend)].Get();
			if (Pipeline != Bound)
			{
				SDL_BindGPUGraphicsPipeline(Pass.Handle(), Pipeline);
				SDL_BindGPUVertexBuffers(Pass.Handle(), 0, &VertexBinding, 1);
				SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, Textures, static_cast<Uint32>(OwnTextures));
				SDL_BindGPUFragmentSamplers(Pass.Handle(), static_cast<Uint32>(OwnTextures), Replacements.data(), static_cast<Uint32>(Replacements.size()));
				Bound = Pipeline;
			}
			PixelParameters.DrawPass = static_cast<uint32>(Run.Pass);
			PixelParameters.ColorScale = ColorScaleOf(Run);
			PixelParameters.OutputAlpha = OutputAlphaOf(Run);
			PixelParameters.AddsColor = AddsColor(Run) ? 1 : 0;
			SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &PixelParameters, sizeof(PixelParameters));
			SDL_DrawGPUPrimitives(Pass.Handle(), Run.VertexCount, 1, Prepared.FirstVertex + Run.FirstVertex, 0);
		}
	}
}
