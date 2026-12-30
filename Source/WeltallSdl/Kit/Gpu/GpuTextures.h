#pragma once

#include "Kit/Gpu/GpuResource.h"

#include <SDL3/SDL_platform_defines.h>

#include <cstddef>
#include <functional>
#include <span>

namespace SdlKit
{
	/** The side of the largest texture to ask for, which SDL does not tell: what every GPU the platforms' programs run on holds. */
#if defined(SDL_PLATFORM_ANDROID)
	inline constexpr int MostTextureSize = 8192;
#else
	inline constexpr int MostTextureSize = 16384;
#endif

	/** A 2D texture of one level; empty when the GPU cannot make it (SDL_GetError says why). */
	FGpuTexture MakeTexture(SDL_GPUDevice* Device, SDL_GPUTextureFormat Format, int Width, int Height, SDL_GPUTextureUsageFlags Usage,
		SDL_GPUSampleCount Samples = SDL_GPU_SAMPLECOUNT_1);

	/** Records the copy of Source, which holds all of Texture's Width x Height texels row by row, into it. */
	void CopyToTexture(SDL_GPUCopyPass* Copy, SDL_GPUTransferBuffer* Source, SDL_GPUTexture* Texture, int Width, int Height);

	/**
	 * A part of a texture, and where its texels are in what it is copied from: from Offset bytes on, its rows end to end.
	 * SDL's Metal driver reads them no other way, whatever the length of a row it is told.
	 */
	struct FTexturePart
	{
		int X = 0;
		int Y = 0;
		int Width = 0;
		int Height = 0;
		Uint32 Offset = 0;
	};
	void CopyToTexture(SDL_GPUCopyPass* Copy, SDL_GPUTransferBuffer* Source, SDL_GPUTexture* Texture, const FTexturePart& Part);

	/** Bytes ready to be copied from; empty when there is no room for them. */
	FGpuTransferBuffer MakeFilledTransfer(SDL_GPUDevice* Device, std::span<const std::byte> Bytes);
	/** The same with Size bytes that Fill writes. */
	FGpuTransferBuffer MakeFilledTransfer(SDL_GPUDevice* Device, std::size_t Size, const std::function<void(std::span<std::byte>)>& Fill);

	/** A texture to sample holding Texels, row by row, once Copy has run; empty when it cannot be made. */
	FGpuTexture MakeFilledTexture(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUTextureFormat Format, int Width, int Height,
		std::span<const std::byte> Texels);
}
