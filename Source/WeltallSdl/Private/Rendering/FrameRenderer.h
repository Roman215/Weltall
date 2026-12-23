#pragma once

#include "Display/DisplayFrame.h"
#include "Foundation/Types.h"
#include "Kit/Gpu/GpuCommon.h"
#include "Kit/Gpu/KeptTexture.h"
#include "Presentation/DisplayOptions.h"
#include "Presentation/TouchControls.h"
#include "Rendering/DisplayPictures.h"

#include <SDL3/SDL_gpu.h>

#include <array>
#include <memory>

namespace Weltall::Sdl
{
	class FCrtRenderer;
	class FDrawListRenderer;
	class FMovieRenderer;
	class FPicturePasses;
	class FPictureRenderer;
	class FSceneRenderer;
	class FTouchControlsRenderer;
	class FVramRenderer;

	/**
	 * Draws the game's display frames, made of what one FGpuDisplayDevice keeps, into targets of one format: a window's swap
	 * chain, or a picture to save.
	 */
	class FFrameRenderer
	{
	public:
		/** Null when the GPU cannot draw them (SDL_GetError says why). */
		static std::unique_ptr<FFrameRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat);

		~FFrameRenderer();

		/**
		 * Records the commands that draw Frame into Target, Width x Height pixels: its layers in their order, on black, in the
		 * part of it the player's options give the picture, stretched to 4:3 and as a CRT shows it where they say so, and the
		 * touch controls, laid out for the whole of it, over that.
		 */
		void Render(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, int32 Width, int32 Height, const FDisplayOptions& Options, const FDisplayFrame& Frame,
			const FTouchControlsDraw& Touch = {});

	private:
		/** A frame while its layers are made ready. */
		struct FReadying;

		FFrameRenderer() = default;

		/** The frame shown on the whole of Target as the options say. */
		void Show(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, int32 Width, int32 Height, const FDisplayOptions& Options, const FDisplayFrame& Frame,
			bool bTouchOverlay);
		void Draw(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, const FFramePlace& Place, const FDisplayFrame& Frame);

		/** What a layer draws from, brought up to date in passes of its own: the VRAMs, and the pictures of earlier frames. */
		void DrawSources(SDL_GPUCommandBuffer* Commands, const FFramePlace& Place, const FDisplayLayer& Layer);
		void Follow(SDL_GPUCommandBuffer* Commands, const std::shared_ptr<IDisplayVram>& Vram);
		/** The picture for a use at Place, drawn unless it has been; null of a frame without layers. */
		SDL_GPUTexture* DrawPicture(SDL_GPUCommandBuffer* Commands, const std::shared_ptr<IDisplayPicture>& Picture, EPictureUse Use, const FFramePlace& Place);

		/** A layer of the frame made ready, in its copy pass. */
		void Ready(FReadying& Frame, const FDisplayListPart& Part);
		void Ready(FReadying& Frame, const std::shared_ptr<const FDisplayMovie>& Movie);
		void Ready(FReadying& Frame, const FDisplayScene& Scene);
		void Ready(FReadying& Frame, const FDisplayPicture& Picture);
		void Ready(FReadying& Frame, const FDisplayBlurredPicture& Blurred);
		void Ready(FReadying& Frame, const FDisplayTransition& Transition);
		void Ready(FReadying& Frame, const FDisplayScreenWave& Wave);
		void Ready(FReadying& Frame, const FDisplayTrails& Trails);

		SDL_GPUDevice* Device = nullptr;
		SDL_GPUTextureFormat Format = SDL_GPU_TEXTUREFORMAT_INVALID;
		SdlKit::FGpuCommon Common;
		std::unique_ptr<FDrawListRenderer> DrawLists;
		std::unique_ptr<FMovieRenderer> Movies;
		std::unique_ptr<FPictureRenderer> Pictures;
		std::unique_ptr<FPicturePasses> Passes;
		std::unique_ptr<FSceneRenderer> Scenes;
		std::unique_ptr<FVramRenderer> Vrams;
		std::unique_ptr<FCrtRenderer> Crt;
		std::unique_ptr<FTouchControlsRenderer> TouchControls;
		/** The frame composed before it is stretched or shown as a CRT does. */
		SdlKit::FKeptTexture Composed;
		/** Where a picture is blurred time and again, as large as the frame. */
		FPictureBuffers Blurring;
	};
}
