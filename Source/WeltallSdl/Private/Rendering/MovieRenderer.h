#pragma once

#include "Kit/Gpu/GpuResource.h"
#include "Presentation/GameScreen.h"
#include "Presentation/ScreenLayout.h"

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

namespace SdlKit
{
	class FGpuCommon;
	class FRenderPass;
}

namespace Weltall::Sdl
{
	class FMoviePictureTexture;

	/**
	 * Draws movies' pictures (ScreenMovie.hlsl), those of the Upscaled filter brought to their larger size first
	 * (MovieUpscale.hlsl, whose steps MovieUpscale describes), into targets of one format.
	 */
	class FMovieRenderer
	{
	public:
		/** Where a picture is drawn: its top left Window.Width x Window.Height pixels at Window's place on a screen filling ScreenRect of a target. */
		struct FPlacement
		{
			FDisplayRect ScreenRect;
			FScreenSize Screen;
			FScreenRect Window;
		};

		/** Null when its shaders or pipelines cannot be made (SDL_GetError says why). Common must outlive it. */
		static std::unique_ptr<FMovieRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, const SdlKit::FGpuCommon& Common);

		/** Upscales a picture whose filter does, unless it is the one upscaled last. Outside any pass, once the picture was sent. */
		void Upscale(SDL_GPUCommandBuffer* Commands, const FMoviePictureTexture& Picture);

		/** Draws a picture, sent and upscaled, over a target of Create's format. */
		void Draw(const SdlKit::FRenderPass& Pass, const FMoviePictureTexture& Picture, const FPlacement& Placement) const;

	private:
		/** The upscaler's shaders (MovieUpscale.hlsl), its steps in their order and the display's. */
		enum class EStep : uint8
		{
			Guide,
			KeepColour,
			Diagonals,
			Rest,
			Edges,
			Blur,
			Warp,
			Display,
			Count,
		};

		/** A step's picture, kept for the next movie picture. */
		struct FStepTarget
		{
			SdlKit::FGpuTexture Texture;
			int32 Width = 0;
			int32 Height = 0;
		};

		struct FUpscaleParameters;
		struct FStepInputs;

		FMovieRenderer() = default;

		/** Runs Step over the whole of the target after the last one's, Width x Height, and returns it; null where the GPU has no room. */
		SDL_GPUTexture* Run(SDL_GPUCommandBuffer* Commands, const FMoviePictureTexture& Picture, EStep Step, const FStepInputs& Inputs,
			const FUpscaleParameters& Parameters, int32 Width, int32 Height);
		/** Binds what the upscaler's shaders read: every slot, those a step does not read filled with what fits them. */
		void Bind(const SdlKit::FRenderPass& Pass, const FMoviePictureTexture& Picture, EStep Step, const FStepInputs& Inputs,
			const FUpscaleParameters& Parameters) const;

		SDL_GPUDevice* Device = nullptr;
		const SdlKit::FGpuCommon* Common = nullptr;
		SdlKit::FGpuPipeline SmoothPipeline;
		std::array<SdlKit::FGpuPipeline, static_cast<std::size_t>(EStep::Count)> StepPipelines;
		std::vector<FStepTarget> Targets;
		std::size_t NextTarget = 0;
		/** The last step's target and the number of the picture upscaled there; 0 before the first. */
		SDL_GPUTexture* UpscaledImage = nullptr;
		uint64 UpscaledNumber = 0;
	};
}
