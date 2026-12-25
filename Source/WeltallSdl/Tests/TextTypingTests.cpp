#include "Input/TextTyping.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;
using namespace Weltall::Sdl;

namespace
{
	SDL_Event Letters(const char* Text)
	{
		SDL_Event Event{};
		Event.type = SDL_EVENT_TEXT_INPUT;
		Event.text.text = Text;
		return Event;
	}

	SDL_Event KeyDown(SDL_Scancode Key, bool bRepeat = false)
	{
		SDL_Event Event{};
		Event.type = SDL_EVENT_KEY_DOWN;
		Event.key.scancode = Key;
		Event.key.down = true;
		Event.key.repeat = bRepeat;
		return Event;
	}
}

TEST_CASE("Letters and the backspace key type the text the menu asks for, and a touch ends it", "[Sdl]")
{
	FTextTyping Keyboard;
	CHECK_FALSE(Keyboard.HandleEvent(Letters("early")));
	Keyboard.Typing().Start("", false);
	// The keys are heard elsewhere too: only a touch is the typing's alone.
	CHECK_FALSE(Keyboard.HandleEvent(Letters("Fe")));
	CHECK_FALSE(Keyboard.HandleEvent(Letters("i\xC3\xA9")));
	CHECK(Keyboard.Typing().Text() == "Fei\xC3\xA9");
	CHECK_FALSE(Keyboard.HandleEvent(KeyDown(SDL_SCANCODE_BACKSPACE)));
	CHECK_FALSE(Keyboard.HandleEvent(KeyDown(SDL_SCANCODE_BACKSPACE, true)));
	CHECK_FALSE(Keyboard.HandleEvent(KeyDown(SDL_SCANCODE_RETURN)));
	CHECK(Keyboard.Typing().Text() == "Fe");

	SDL_Event Touch{};
	Touch.type = SDL_EVENT_FINGER_DOWN;
	CHECK(Keyboard.HandleEvent(Touch));
	CHECK(Keyboard.Typing().End() == ETypingEnd::Cancelled);
	CHECK(Keyboard.Typing().Text() == "Fe");
	Keyboard.Typing().Stop();
	CHECK_FALSE(Keyboard.HandleEvent(Touch));
}
