#pragma once

#include <SDL3/SDL_events.h>

#include <string_view>

namespace SdlKit
{
	/**
	 * The names of keys and mouse buttons, as Unreal Engine has them ("SpaceBar", "One", "MiddleMouseButton"): settings written
	 * by either of a game's frontends serve both. A letter, digit or sign goes by what the player's keyboard layout prints on
	 * its key, any other key by its place. Empty for a key without a name.
	 */
	std::string_view KeyName(const SDL_KeyboardEvent& Event);
	std::string_view MouseButtonName(Uint8 Button);
}
