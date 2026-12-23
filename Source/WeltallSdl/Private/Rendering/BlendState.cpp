#include "Rendering/BlendState.h"

namespace Weltall::Sdl
{
	SDL_GPUColorTargetBlendState BlendState(EBlendState Blend)
	{
		SDL_GPUColorTargetBlendState State{};
		State.enable_color_write_mask = true;
		State.color_write_mask = Blend == EBlendState::None ? SDL_GPUColorComponentFlags{0}
			: static_cast<SDL_GPUColorComponentFlags>(SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B);
		State.enable_blend = Blend != EBlendState::None && Blend != EBlendState::Replace;
		State.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
		State.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
		State.color_blend_op = SDL_GPU_BLENDOP_ADD;
		State.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
		State.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
		State.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
		if (Blend == EBlendState::Average)
		{
			State.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
			State.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
		}
		else if (Blend == EBlendState::Premultiplied)
		{
			State.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
		}
		else if (Blend == EBlendState::Subtract)
		{
			State.color_blend_op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
		}
		return State;
	}
}
