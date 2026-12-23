#pragma once

#include "Kit/Gpu/GpuTextures.h"

namespace SdlKit
{
	/** A texture drawn into anew each time it is used, kept while its size and samples stay. */
	struct FKeptTexture
	{
		FGpuTexture Texture;
		int Width = 0;
		int Height = 0;
		SDL_GPUSampleCount Samples = SDL_GPU_SAMPLECOUNT_1;

		/** Null when the GPU cannot make it (SDL_GetError says why). */
		SDL_GPUTexture* Fit(SDL_GPUDevice* Device, SDL_GPUTextureFormat Format, int InWidth, int InHeight,
			SDL_GPUSampleCount InSamples = SDL_GPU_SAMPLECOUNT_1, SDL_GPUTextureUsageFlags Usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER)
		{
			if (!Texture || Width != InWidth || Height != InHeight || Samples != InSamples)
			{
				Texture = MakeTexture(Device, Format, InWidth, InHeight, Usage, InSamples);
				Width = InWidth;
				Height = InHeight;
				Samples = InSamples;
			}
			return Texture.Get();
		}
	};
}
