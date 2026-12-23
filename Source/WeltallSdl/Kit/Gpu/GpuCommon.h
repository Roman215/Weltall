#pragma once

#include "Kit/Gpu/GpuResource.h"

namespace SdlKit
{
	/** What the renderers' passes share: the samplers textures are read through, each clamping at their edges, and a clear texture. */
	class FGpuCommon
	{
	public:
		/** False when the GPU cannot make them (SDL_GetError says why). */
		bool Create(SDL_GPUDevice* Device);

		/** A texture's own texels; it goes beside those the shaders read texel by texel too, which SDL binds with a sampler. */
		SDL_GPUTextureSamplerBinding ReadNearest(SDL_GPUTexture* Texture) const { return {Texture, Nearest.Get()}; }
		SDL_GPUTextureSamplerBinding ReadLinear(SDL_GPUTexture* Texture) const { return {Texture, Linear.Get()}; }

		/** One transparent black pixel, for a slot whose picture a draw is without. */
		SDL_GPUTexture* Clear() const { return ClearTexture.Get(); }

	private:
		FGpuSampler Nearest;
		FGpuSampler Linear;
		FGpuTexture ClearTexture;
	};
}
