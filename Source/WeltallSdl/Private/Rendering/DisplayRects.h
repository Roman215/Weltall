#pragma once

#include "Presentation/ScreenLayout.h"

#include <SDL3/SDL_rect.h>

namespace Weltall::Sdl
{
	inline SDL_Rect ToSdl(const FDisplayRect& Rect)
	{
		return {Rect.X, Rect.Y, Rect.Width, Rect.Height};
	}
}
