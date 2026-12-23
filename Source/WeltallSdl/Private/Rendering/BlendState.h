#pragma once

#include "Foundation/Types.h"

#include <SDL3/SDL_gpu.h>

namespace Weltall::Sdl
{
	/** How a draw's pixels meet the target's colours, as the console's GPU blends them; none touches the target's alpha. */
	enum class EBlendState : uint8
	{
		/** They write no colour. */
		None,
		Replace,
		/** Between the two by the pixel's alpha. */
		Average,
		Add,
		/** The pixel taken from what is there. */
		Subtract,
		/** Over what is there by the pixel's alpha, which its colours are multiplied by already. */
		Premultiplied,
		Count,
	};

	SDL_GPUColorTargetBlendState BlendState(EBlendState Blend);
}
