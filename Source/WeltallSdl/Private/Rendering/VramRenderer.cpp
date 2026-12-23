#include "Rendering/VramRenderer.h"

#include "FieldScreenUnitsMainPS.h"
#include "Kit/Gpu/FullscreenPipeline.h"
#include "Kit/Gpu/GpuCommon.h"
#include "Kit/Gpu/GpuTextures.h"
#include "Kit/Gpu/RenderPass.h"
#include "Graphics/TextureUpscale.h"
#include "Rendering/VramTexture.h"
#include "TextureUpscaleDoublePS.h"

#include <iterator>
#include <utility>

namespace Weltall::Sdl
{
	namespace
	{
		/** FieldScreenUnits.hlsl's uniforms, padded to the 16 bytes uniform buffers are counted in, as the others. */
		struct FUnitsParameters
		{
			int32 RectStart[2] = {};
			int32 ScreenOffset[2] = {};
			uint32 Brightness = 0;
			uint32 HasSource = 0;
			uint32 Padding[2] = {};
		};

		/** TextureUpscale.hlsl's uniforms. */
		struct FDoubleParameters
		{
			uint32 TexelsPerUnit = 0;
			uint32 Scale = 0;
			uint32 Padding[2] = {};
		};

		/** The depths whose texels are upscaled, in the order FVramTexture keeps them, and how many of their texels a unit holds. */
		constexpr struct
		{
			ETextureDepth Depth;
			uint32 TexelsPerUnit;
		} UpscaledDepths[] = {{ETextureDepth::Indexed4, 4}, {ETextureDepth::Indexed8, 2}};
	}

	std::unique_ptr<FVramRenderer> FVramRenderer::Create(SDL_GPUDevice* Device, const SdlKit::FGpuCommon& Common)
	{
		std::unique_ptr<FVramRenderer> Renderer(new FVramRenderer());
		Renderer->Device = Device;
		Renderer->Common = &Common;
		SdlKit::FShaderBindings Bindings;
		Bindings.Samplers = 1;
		Bindings.UniformBuffers = 1;
		Renderer->UnitsPipeline = SdlKit::MakeFullscreenPipeline(Device, {FieldScreenUnitsMainPSSpirv, FieldScreenUnitsMainPSMsl, "MainPS"}, Bindings,
			SDL_GPU_TEXTUREFORMAT_R16_UINT);
		Bindings.Samplers = 3;
		Renderer->DoublePipeline = SdlKit::MakeFullscreenPipeline(Device, {TextureUpscaleDoublePSSpirv, TextureUpscaleDoublePSMsl, "DoublePS"}, Bindings,
			SDL_GPU_TEXTUREFORMAT_R8_UINT);
		return Renderer->UnitsPipeline && Renderer->DoublePipeline ? std::move(Renderer) : nullptr;
	}

	void FVramRenderer::WriteScreen(SDL_GPUCommandBuffer* Commands, const FVramTexture& Vram, const FFieldScreenInVram& Region, SDL_GPUTexture* Picture) const
	{
		if (Vram.Units() == nullptr)
		{
			return;
		}
		const SdlKit::FRenderPass Pass = SdlKit::FRenderPass::Over(Commands, Vram.Units(), FVram::Width, FVram::Rows);
		if (!Pass.SetArea({Region.Rect.X, Region.Rect.Y, Region.Rect.Width, Region.Rect.Height}))
		{
			return;
		}
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), UnitsPipeline.Get());
		const SDL_GPUTextureSamplerBinding Source = Common->ReadNearest(Picture != nullptr ? Picture : Common->Clear());
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, &Source, 1);
		const FUnitsParameters Parameters{{Region.Rect.X, Region.Rect.Y}, {Region.ScreenX, Region.ScreenY}, Region.Brightness, Picture != nullptr ? 1u : 0u};
		SDL_PushGPUFragmentUniformData(Commands, 0, &Parameters, sizeof(Parameters));
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
	}

	void FVramRenderer::Upscale(SDL_GPUCommandBuffer* Commands, FVramTexture& Vram) const
	{
		if (!Vram.Edges || Vram.Units() == nullptr)
		{
			return;
		}
		constexpr SDL_GPUTextureUsageFlags Usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
		const auto SizeOf = [](uint32 TexelsPerUnit, int32 Scale)
		{
			return std::pair(FVram::Width * static_cast<int32>(TexelsPerUnit) * Scale, FVram::Height * Scale);
		};
		for (std::size_t Index = 0; Index < std::size(UpscaledDepths); ++Index)
		{
			FVramTexture::FUpscaledTexels& Texels = Vram.Texels[Index];
			if (!Texels.Doubled || !Texels.Upscaled)
			{
				const auto [HalfWidth, HalfHeight] = SizeOf(UpscaledDepths[Index].TexelsPerUnit, 2);
				const auto [Width, Height] = SizeOf(UpscaledDepths[Index].TexelsPerUnit, TextureUpscale::Factor);
				Texels.Doubled = SdlKit::MakeTexture(Device, SDL_GPU_TEXTUREFORMAT_R8_UINT, HalfWidth, HalfHeight, Usage);
				Texels.Upscaled = SdlKit::MakeTexture(Device, SDL_GPU_TEXTUREFORMAT_R8_UINT, Width, Height, Usage);
				if (!Texels.Doubled || !Texels.Upscaled)
				{
					// The scenes are drawn crisp.
					Vram.Texels = {};
					return;
				}
				Vram.ChangedTiles = FVram::EveryTile();
			}
		}
		const std::vector<FVramRect> Rects = TextureUpscale::RectsToRedo(std::exchange(Vram.ChangedTiles, FVramTiles{}));
		if (Rects.empty())
		{
			return;
		}
		static_assert(TextureUpscale::Factor == 4);
		for (std::size_t Index = 0; Index < std::size(UpscaledDepths); ++Index)
		{
			const auto [Depth, TexelsPerUnit] = UpscaledDepths[Index];
			const FVramTexture::FUpscaledTexels& Texels = Vram.Texels[Index];
			for (const int32 Scale : {1, 2})
			{
				const auto [Width, Height] = SizeOf(TexelsPerUnit, Scale * 2);
				const SdlKit::FRenderPass Pass = SdlKit::FRenderPass::Over(Commands, Scale == 1 ? Texels.Doubled.Get() : Texels.Upscaled.Get(), Width, Height);
				SDL_BindGPUGraphicsPipeline(Pass.Handle(), DoublePipeline.Get());
				const SDL_GPUTextureSamplerBinding Sources[] = {
					Common->ReadNearest(Vram.Units()),
					Common->ReadNearest(Vram.Edges.Get()),
					Common->ReadNearest(Scale == 1 ? Vram.Units() : Texels.Doubled.Get()),
				};
				SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, Sources, static_cast<Uint32>(std::size(Sources)));
				const FDoubleParameters Parameters{TexelsPerUnit, static_cast<uint32>(Scale)};
				SDL_PushGPUFragmentUniformData(Commands, 0, &Parameters, sizeof(Parameters));
				for (const FVramRect& Rect : Rects)
				{
					const TextureUpscale::FTexelRect Over = TextureUpscale::TexelsOver(Rect, Depth, Scale * 2);
					if (Pass.SetArea({Over.X, Over.Y, Over.Width, Over.Height}))
					{
						SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
					}
				}
			}
		}
	}
}
