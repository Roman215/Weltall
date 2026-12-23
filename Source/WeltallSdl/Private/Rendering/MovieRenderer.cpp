#include "Rendering/MovieRenderer.h"

#include "Kit/Gpu/FullscreenPipeline.h"
#include "Kit/Gpu/GpuCommon.h"
#include "Kit/Gpu/GpuTextures.h"
#include "Kit/Gpu/RenderPass.h"
#include "Graphics/MovieUpscale.h"
#include "MovieUpscaleBlurPS.h"
#include "MovieUpscaleDiagonalsPS.h"
#include "MovieUpscaleDisplayPS.h"
#include "MovieUpscaleEdgesPS.h"
#include "MovieUpscaleGuidePS.h"
#include "MovieUpscaleKeepColourPS.h"
#include "MovieUpscaleRestPS.h"
#include "MovieUpscaleWarpPS.h"
#include "Rendering/DisplayRects.h"
#include "Rendering/MovieTextures.h"
#include "ScreenMovieMainPS.h"

#include <algorithm>
#include <iterator>

namespace Weltall::Sdl
{
	namespace
	{
		/** The upscaled images' texels: Y, Cb, Cr and a zero, in the decoder's integers. */
		constexpr SDL_GPUTextureFormat ImageFormat = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_INT;
		constexpr SDL_GPUTextureFormat StrengthFormat = SDL_GPU_TEXTUREFORMAT_R16_INT;

		/** ScreenMovie.hlsl's uniforms. */
		struct FSmoothParameters
		{
			float ScreenRect[4] = {};
			float Placement[4] = {};
			float ScreenSize[2] = {};
			float PictureSize[2] = {};
		};
		static_assert(sizeof(FSmoothParameters) == 48);
	}

	/** MovieUpscale.hlsl's uniforms; each step reads its share. */
	struct FMovieRenderer::FUpscaleParameters
	{
		int32 ImageSize[2] = {};
		int32 NoiseFloor = 0;
		int32 ChromaNoise = 0;
		int32 DisplayRect[4] = {};
		int32 Placement[4] = {};
		int32 Direction[2] = {};
		int32 ScreenSize[2] = {};
	};

	struct FMovieRenderer::FStepInputs
	{
		SDL_GPUTexture* Image = nullptr;
		SDL_GPUTexture* Strength = nullptr;
		SDL_GPUTexture* Line = nullptr;
	};

	std::unique_ptr<FMovieRenderer> FMovieRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, const SdlKit::FGpuCommon& Common)
	{
		std::unique_ptr<FMovieRenderer> Renderer(new FMovieRenderer());
		Renderer->Device = Device;
		Renderer->Common = &Common;
		SdlKit::FShaderBindings SmoothBindings;
		SmoothBindings.Samplers = 3;
		SmoothBindings.UniformBuffers = 1;
		Renderer->SmoothPipeline = SdlKit::MakeFullscreenPipeline(Device, {ScreenMovieMainPSSpirv, ScreenMovieMainPSMsl, "MainPS"}, SmoothBindings, TargetFormat);
		if (!Renderer->SmoothPipeline)
		{
			return nullptr;
		}

		static_assert(sizeof(FUpscaleParameters) == 64);
		SdlKit::FShaderBindings StepBindings;
		StepBindings.Samplers = 5;
		StepBindings.UniformBuffers = 1;
		const struct
		{
			EStep Step;
			SdlKit::FShaderCode Code;
			SDL_GPUTextureFormat Format;
		} Steps[] = {
			{EStep::Guide, {MovieUpscaleGuidePSSpirv, MovieUpscaleGuidePSMsl, "GuidePS"}, ImageFormat},
			{EStep::KeepColour, {MovieUpscaleKeepColourPSSpirv, MovieUpscaleKeepColourPSMsl, "KeepColourPS"}, ImageFormat},
			{EStep::Diagonals, {MovieUpscaleDiagonalsPSSpirv, MovieUpscaleDiagonalsPSMsl, "DiagonalsPS"}, ImageFormat},
			{EStep::Rest, {MovieUpscaleRestPSSpirv, MovieUpscaleRestPSMsl, "RestPS"}, ImageFormat},
			{EStep::Edges, {MovieUpscaleEdgesPSSpirv, MovieUpscaleEdgesPSMsl, "EdgesPS"}, StrengthFormat},
			{EStep::Blur, {MovieUpscaleBlurPSSpirv, MovieUpscaleBlurPSMsl, "BlurPS"}, StrengthFormat},
			{EStep::Warp, {MovieUpscaleWarpPSSpirv, MovieUpscaleWarpPSMsl, "WarpPS"}, ImageFormat},
			{EStep::Display, {MovieUpscaleDisplayPSSpirv, MovieUpscaleDisplayPSMsl, "DisplayPS"}, TargetFormat},
		};
		for (const auto& Step : Steps)
		{
			SdlKit::FGpuPipeline& Pipeline = Renderer->StepPipelines[static_cast<std::size_t>(Step.Step)];
			Pipeline = SdlKit::MakeFullscreenPipeline(Device, Step.Code, StepBindings, Step.Format);
			if (!Pipeline)
			{
				return nullptr;
			}
		}
		return Renderer;
	}

	void FMovieRenderer::Bind(const SdlKit::FRenderPass& Pass, const FMoviePictureTexture& Picture, EStep Step, const FStepInputs& Inputs,
		const FUpscaleParameters& Parameters) const
	{
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), StepPipelines[static_cast<std::size_t>(Step)].Get());
		const SDL_GPUTextureSamplerBinding Slots[] = {
			Common->ReadNearest(Picture.Luma()),
			Common->ReadNearest(Picture.Chroma()),
			Common->ReadNearest(Inputs.Image != nullptr ? Inputs.Image : Picture.Chroma()),
			Common->ReadNearest(Inputs.Strength != nullptr ? Inputs.Strength : Picture.Luma()),
			Common->ReadLinear(Inputs.Line != nullptr ? Inputs.Line : Common->Clear()),
		};
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, Slots, static_cast<Uint32>(std::size(Slots)));
		SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &Parameters, sizeof(Parameters));
	}

	SDL_GPUTexture* FMovieRenderer::Run(SDL_GPUCommandBuffer* Commands, const FMoviePictureTexture& Picture, EStep Step, const FStepInputs& Inputs,
		const FUpscaleParameters& Parameters, int32 Width, int32 Height)
	{
		if (NextTarget == Targets.size())
		{
			Targets.emplace_back();
		}
		FStepTarget& Target = Targets[NextTarget++];
		if (!Target.Texture || Target.Width != Width || Target.Height != Height)
		{
			const SDL_GPUTextureFormat Format = Step == EStep::Edges || Step == EStep::Blur ? StrengthFormat : ImageFormat;
			Target = {SdlKit::MakeTexture(Device, Format, Width, Height, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER), Width, Height};
			if (!Target.Texture)
			{
				return nullptr;
			}
		}
		SDL_GPUColorTargetInfo Color{};
		Color.texture = Target.Texture.Get();
		Color.load_op = SDL_GPU_LOADOP_DONT_CARE;
		Color.store_op = SDL_GPU_STOREOP_STORE;
		// A frame before may still be drawn from it.
		Color.cycle = true;
		const SdlKit::FRenderPass Pass(Commands, Color, Width, Height);
		Bind(Pass, Picture, Step, Inputs, Parameters);
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
		return Target.Texture.Get();
	}

	void FMovieRenderer::Upscale(SDL_GPUCommandBuffer* Commands, const FMoviePictureTexture& Picture)
	{
		if (Picture.Filter() != EMovieFilter::Upscaled || Picture.Number() == UpscaledNumber || Picture.Luma() == nullptr || Picture.Chroma() == nullptr)
		{
			return;
		}
		UpscaledNumber = Picture.Number();
		UpscaledImage = nullptr;
		NextTarget = 0;
		int32 Width = Picture.Width();
		int32 Height = Picture.Height();
		FUpscaleParameters Parameters;
		Parameters.ImageSize[0] = Width;
		Parameters.ImageSize[1] = Height;
		Parameters.NoiseFloor = MovieUpscale::NoiseFloor(Picture.QuantScale());
		Parameters.ChromaNoise = MovieUpscale::ChromaNoise(Picture.QuantScale());
		SDL_GPUTexture* Image = Run(Commands, Picture, EStep::Guide, {}, Parameters, Width, Height);
		if (Image != nullptr)
		{
			Image = Run(Commands, Picture, EStep::KeepColour, {Image}, Parameters, Width, Height);
		}
		for (int32 Doubling = 1; Image != nullptr && Doubling < MovieUpscale::Factor; Doubling *= 2)
		{
			Width *= 2;
			Height *= 2;
			Image = Run(Commands, Picture, EStep::Diagonals, {Image}, Parameters, Width, Height);
			Parameters.ImageSize[0] = Width;
			Parameters.ImageSize[1] = Height;
			Image = Image != nullptr ? Run(Commands, Picture, EStep::Rest, {Image}, Parameters, Width, Height) : nullptr;
		}
		SDL_GPUTexture* Strength = Image != nullptr ? Run(Commands, Picture, EStep::Edges, {Image}, Parameters, Width, Height) : nullptr;
		for (int32 Axis = 0; Strength != nullptr && Axis < 2; ++Axis)
		{
			Parameters.Direction[0] = 1 - Axis;
			Parameters.Direction[1] = Axis;
			Strength = Run(Commands, Picture, EStep::Blur, {nullptr, Strength}, Parameters, Width, Height);
		}
		UpscaledImage = Strength != nullptr ? Run(Commands, Picture, EStep::Warp, {Image, Strength}, Parameters, Width, Height) : nullptr;
	}

	void FMovieRenderer::Draw(const SdlKit::FRenderPass& Pass, const FMoviePictureTexture& Picture, const FPlacement& Placement) const
	{
		const FDisplayRect& Rect = Placement.ScreenRect;
		const FScreenRect& Window = Placement.Window;
		if (Picture.Filter() == EMovieFilter::Upscaled)
		{
			if (UpscaledImage == nullptr || Picture.Number() != UpscaledNumber)
			{
				return;
			}
			FUpscaleParameters Parameters;
			Parameters.ImageSize[0] = Picture.Width() * MovieUpscale::Factor;
			Parameters.ImageSize[1] = Picture.Height() * MovieUpscale::Factor;
			const int32 DisplayRect[4] = {Rect.X, Rect.Y, Rect.Width, Rect.Height};
			const int32 Place[4] = {Window.X, Window.Y, Window.Width, Window.Height};
			std::copy(std::begin(DisplayRect), std::end(DisplayRect), Parameters.DisplayRect);
			std::copy(std::begin(Place), std::end(Place), Parameters.Placement);
			Parameters.ScreenSize[0] = Placement.Screen.Width;
			Parameters.ScreenSize[1] = Placement.Screen.Height;
			if (Pass.SetArea(ToSdl(Rect)))
			{
				Bind(Pass, Picture, EStep::Display, {UpscaledImage, nullptr, Picture.Line()}, Parameters);
				SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
			}
			return;
		}
		if (Picture.Luma() == nullptr || Picture.Chroma() == nullptr || !Pass.SetArea(ToSdl(Rect)))
		{
			return;
		}
		FSmoothParameters Parameters;
		const float ScreenRect[4] = {static_cast<float>(Rect.X), static_cast<float>(Rect.Y), static_cast<float>(Rect.Width), static_cast<float>(Rect.Height)};
		const float Place[4] = {static_cast<float>(Window.X), static_cast<float>(Window.Y), static_cast<float>(Window.Width), static_cast<float>(Window.Height)};
		std::copy(std::begin(ScreenRect), std::end(ScreenRect), Parameters.ScreenRect);
		std::copy(std::begin(Place), std::end(Place), Parameters.Placement);
		Parameters.ScreenSize[0] = static_cast<float>(Placement.Screen.Width);
		Parameters.ScreenSize[1] = static_cast<float>(Placement.Screen.Height);
		Parameters.PictureSize[0] = static_cast<float>(Picture.Width());
		Parameters.PictureSize[1] = static_cast<float>(Picture.Height());
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), SmoothPipeline.Get());
		const SDL_GPUTextureSamplerBinding Slots[] = {
			Common->ReadLinear(Picture.Luma()),
			Common->ReadLinear(Picture.Chroma()),
			Common->ReadLinear(Picture.Line() != nullptr ? Picture.Line() : Common->Clear()),
		};
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, Slots, static_cast<Uint32>(std::size(Slots)));
		SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &Parameters, sizeof(Parameters));
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
	}
}
