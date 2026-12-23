#include "Rendering/PictureRenderer.h"

#include "FieldPictureMainPS.h"
#include "FieldPictureMainVS.h"
#include "Rendering/BlendState.h"
#include "Kit/Gpu/Gpu.h"
#include "Kit/Gpu/GpuCommon.h"
#include "Kit/Gpu/RenderPass.h"
#include "Rendering/DisplayRects.h"

#include <cstddef>
#include <iterator>

namespace Weltall::Sdl
{
	namespace
	{
		/** FieldPicture.hlsl's vertex shader's uniforms, padded to the 16 bytes uniform buffers are counted in. */
		struct FVertexParameters
		{
			FFloat4 Placement;
			FFloat4 SourcePlacement;
			float TargetSize[2] = {};
			float Padding[2] = {};
		};
		static_assert(sizeof(FVertexParameters) == 48);

		/** Its pixel shader's. */
		struct FPixelParameters
		{
			float ColorScale = 1.0f;
			float OutputAlpha = 1.0f;
			uint32 BlackIsTransparent = 0;
			uint32 Padding = 0;
		};

		constexpr EBlendState BlendStates[] = {EBlendState::Replace, EBlendState::Add, EBlendState::Average};

		std::size_t PipelineOf(EFieldPictureBlend Blend)
		{
			return Blend == EFieldPictureBlend::Add ? 1 : Blend == EFieldPictureBlend::Average ? 2 : 0;
		}
	}

	std::unique_ptr<FPictureRenderer> FPictureRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, SDL_GPUSampleCount MultisampledCount,
		const SdlKit::FGpuCommon& Common)
	{
		SdlKit::FShaderBindings VertexBindings;
		VertexBindings.UniformBuffers = 1;
		SdlKit::FShaderBindings PixelBindings;
		PixelBindings.Samplers = 1;
		PixelBindings.UniformBuffers = 1;
		const SdlKit::FGpuShader VertexShader(Device, SdlKit::CreateShader(Device, {FieldPictureMainVSSpirv, FieldPictureMainVSMsl, "MainVS"},
			SDL_GPU_SHADERSTAGE_VERTEX, VertexBindings));
		const SdlKit::FGpuShader PixelShader(Device, SdlKit::CreateShader(Device, {FieldPictureMainPSSpirv, FieldPictureMainPSMsl, "MainPS"},
			SDL_GPU_SHADERSTAGE_FRAGMENT, PixelBindings));
		if (!VertexShader || !PixelShader)
		{
			return nullptr;
		}
		const SDL_GPUVertexBufferDescription Buffer{0, sizeof(FVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
		const SDL_GPUVertexAttribute Attributes[] = {
			{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(FVertex, Places)},
			{1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, offsetof(FVertex, Shade)},
		};
		std::unique_ptr<FPictureRenderer> Renderer(new FPictureRenderer());
		Renderer->Device = Device;
		Renderer->Common = &Common;
		for (std::size_t Samples = 0; Samples < Renderer->Pipelines.size(); ++Samples)
		{
			for (std::size_t Blend = 0; Blend < std::size(BlendStates); ++Blend)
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
				Info.multisample_state.sample_count = Samples != 0 ? MultisampledCount : SDL_GPU_SAMPLECOUNT_1;
				Info.target_info.color_target_descriptions = &Target;
				Info.target_info.num_color_targets = 1;
				Renderer->Pipelines[Samples][Blend] = SdlKit::FGpuPipeline(Device, SDL_CreateGPUGraphicsPipeline(Device, &Info));
				if (!Renderer->Pipelines[Samples][Blend])
				{
					return nullptr;
				}
			}
		}
		return Renderer;
	}

	FPictureRenderer::FPrepared FPictureRenderer::Prepare(SDL_GPUTexture* Source, const FFieldPictureDraw& Picture)
	{
		FPrepared Prepared;
		Prepared.Source = Source;
		Prepared.FirstVertex = static_cast<uint32>(FrameVertices.size());
		Prepared.VertexCount = static_cast<uint32>(Picture.Vertices.size());
		Prepared.Placement = Picture.Placement;
		Prepared.SourcePlacement = Picture.SourcePlacement;
		Prepared.ColorScale = Picture.ColorScale;
		Prepared.Blend = Picture.Blend;
		if (Picture.bScissor)
		{
			Prepared.Area = Picture.Scissor;
		}
		const bool bShaded = Picture.Shades.size() == Picture.Vertices.size();
		for (std::size_t Index = 0; Index < Picture.Vertices.size(); ++Index)
		{
			FrameVertices.push_back({Picture.Vertices[Index], bShaded ? Picture.Shades[Index] : 1.0f});
		}
		return Prepared;
	}

	void FPictureRenderer::Upload(SDL_GPUCopyPass* Copy)
	{
		if (!FrameVertices.empty())
		{
			Vertices.Send(Device, Copy, std::as_bytes(std::span(FrameVertices)));
		}
	}

	void FPictureRenderer::Draw(const SdlKit::FRenderPass& Pass, const FPrepared& Prepared, bool bMultisampled) const
	{
		const FDisplayRect Whole{0, 0, Pass.Width(), Pass.Height()};
		if (Prepared.Source == nullptr || Prepared.VertexCount == 0 || Vertices.Get() == nullptr || !Pass.SetArea(ToSdl(Prepared.Area.value_or(Whole))))
		{
			return;
		}
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), Pipelines[bMultisampled ? 1 : 0][PipelineOf(Prepared.Blend)].Get());
		const SDL_GPUBufferBinding VertexBinding{Vertices.Get(), 0};
		SDL_BindGPUVertexBuffers(Pass.Handle(), 0, &VertexBinding, 1);
		const SDL_GPUTextureSamplerBinding Texture = Common->ReadLinear(Prepared.Source);
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, &Texture, 1);
		const FVertexParameters VertexParameters{Prepared.Placement, Prepared.SourcePlacement, {static_cast<float>(Pass.Width()), static_cast<float>(Pass.Height())}};
		SDL_PushGPUVertexUniformData(Pass.Commands(), 0, &VertexParameters, sizeof(VertexParameters));
		FPixelParameters PixelParameters;
		PixelParameters.ColorScale = Prepared.ColorScale;
		PixelParameters.OutputAlpha = Prepared.Blend == EFieldPictureBlend::Average ? 0.5f : 1.0f;
		PixelParameters.BlackIsTransparent = Prepared.Blend == EFieldPictureBlend::OpaqueBlackTransparent ? 1 : 0;
		SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &PixelParameters, sizeof(PixelParameters));
		SDL_DrawGPUPrimitives(Pass.Handle(), Prepared.VertexCount, 1, Prepared.FirstVertex, 0);
	}
}
