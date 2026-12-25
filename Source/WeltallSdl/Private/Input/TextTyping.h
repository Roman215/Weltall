#pragma once

#include "Host/PlayerTyping.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>

namespace Weltall::Sdl
{
	/** The text the menu asks for, typed on the player's keyboard or the one the system shows on the screen, or pasted. */
	class FTextTyping
	{
	public:
		FPlayerTyping& Typing() { return Typed; }

		/** Each frame: text is taken from Window, with the keyboard on the screen where the system has one, while the menu asks for it. */
		void Follow(SDL_Window* Window);
		/** Whether the event was meant for the text alone: a touch beside the keyboard on the screen, which ends the typing. */
		bool HandleEvent(const SDL_Event& Event);

	private:
		FPlayerTyping Typed;
		/** The last text the window was told to take, by its count; 0 for none. */
		uint32 Taken = 0;
	};
}
