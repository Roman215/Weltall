#pragma once

#include "Kit/Gpu/GpuTextures.h"

#include <SDL3/SDL_gpu.h>

#include <functional>
#include <memory>

namespace SdlKit
{
	/**
	 * The GPU a window is drawn with, a frame at a time as its display takes them. Where nobody sees the window
	 * (IsUnattended) and the system shows none, its frames are drawn all the same, into a picture of its size.
	 */
	class FWindowGpu
	{
	public:
		/** Records what draws a frame into Target, Width x Height pixels. */
		using FDrawFrame = std::function<void(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, int Width, int Height)>;

		/** Null when no GPU here takes the shaders or draws into Window, which must outlive it (SDL_GetError says why). */
		static std::unique_ptr<FWindowGpu> Create(SDL_Window* Window);

		~FWindowGpu();
		FWindowGpu(const FWindowGpu&) = delete;
		FWindowGpu& operator=(const FWindowGpu&) = delete;

		SDL_GPUDevice* Device() const { return Made; }
		/** The format of the targets drawn into. */
		SDL_GPUTextureFormat Format() const;

		/**
		 * Draws the next frame once the display takes one; waits about as long where the window shows none (it is minimized).
		 * False when the GPU takes no more (SDL_GetError says why).
		 */
		bool Draw(const FDrawFrame& DrawFrame);

	private:
		FWindowGpu(SDL_Window* InWindow, SDL_GPUDevice* InMade, bool bInShows) : Window(InWindow), Made(InMade), bShows(bInShows) {}

		/** The picture drawn into in place of the window's, of its size now. */
		SDL_GPUTexture* UnseenPicture(Uint32& Width, Uint32& Height);

		SDL_Window* Window;
		SDL_GPUDevice* Made;
		bool bShows;
		FGpuTexture Unseen;
		Uint32 UnseenWidth = 0;
		Uint32 UnseenHeight = 0;
		/** The frames in a row the GPU did not take. */
		int Refused = 0;
	};
}
