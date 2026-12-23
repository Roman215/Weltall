#pragma once

#include <SDL3/SDL_gpu.h>

#include <functional>

namespace SdlKit
{
	/** The format of the pictures SavePicture draws. */
	inline constexpr SDL_GPUTextureFormat PictureFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

	/**
	 * Draws a picture Width x Height pixels large, with the commands Draw records into Target, and saves it as a PNG file at
	 * Path (UTF-8), its alpha as it was drawn; false when it cannot (SDL_GetError says why).
	 */
	bool SavePicture(SDL_GPUDevice* Device, int Width, int Height, const std::function<void(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target)>& Draw,
		const char* Path);
}
