#include "Input/ControlBindings.h"
#include "Kit/KeyNames.h"

#include <SDL3/SDL_keyboard.h>
#include <catch_amalgamated.hpp>

#include <set>
#include <string>

using namespace Weltall;

namespace
{
	/** The name of a key whose layout prints Character on it; without one, of the American layout's. */
	std::string NameOf(SDL_Scancode Scancode, SDL_Keycode Character = SDLK_UNKNOWN)
	{
		SDL_KeyboardEvent Event{};
		Event.scancode = Scancode;
		Event.key = Character != SDLK_UNKNOWN ? Character : SDL_GetKeyFromScancode(Scancode, SDL_KMOD_NONE, true);
		return std::string(SdlKit::KeyName(Event));
	}
}

TEST_CASE("Every key the defaults bind on a keyboard or a mouse is named by a key or button SDL reports", "[Sdl]")
{
	std::set<std::string, std::less<>> Names{"MouseX", "MouseY", "MouseWheelAxis"};
	for (int Scancode = 0; Scancode < SDL_SCANCODE_COUNT; ++Scancode)
	{
		Names.insert(NameOf(static_cast<SDL_Scancode>(Scancode)));
	}
	for (Uint8 Button = SDL_BUTTON_LEFT; Button <= SDL_BUTTON_X2; ++Button)
	{
		Names.emplace(SdlKit::MouseButtonName(Button));
	}
	const FControlBindings Bindings = FControlBindings::Defaults();
	for (int32 Index = 0; Index < ControlActionCount; ++Index)
	{
		for (const std::string& Key : Bindings.Keys(static_cast<EControlAction>(Index)))
		{
			INFO(Key);
			CHECK((FamilyOfKey(Key) == EInputFamily::Gamepad || Names.contains(BoundKeyName(Key))));
		}
	}
}

TEST_CASE("A key's name is the letter or sign its layout prints on it, or its place", "[Sdl]")
{
	CHECK(NameOf(SDL_SCANCODE_W) == "W");
	CHECK(NameOf(SDL_SCANCODE_1) == "One");
	CHECK(NameOf(SDL_SCANCODE_SPACE) == "SpaceBar");
	CHECK(NameOf(SDL_SCANCODE_BACKSPACE) == "BackSpace");
	CHECK(NameOf(SDL_SCANCODE_SEMICOLON) == "Semicolon");
	CHECK(NameOf(SDL_SCANCODE_KP_1) == "NumPadOne");
	// A French keyboard has Z where the American one has W, and M where it has the semicolon.
	CHECK(NameOf(SDL_SCANCODE_W, SDLK_Z) == "Z");
	CHECK(NameOf(SDL_SCANCODE_SEMICOLON, SDLK_M) == "M");
	CHECK(NameOf(SDL_SCANCODE_SLASH, SDLK_EXCLAIM) == "Exclamation");
	// A letter without a name of its own (a German keyboard's) goes by its place.
	CHECK(NameOf(SDL_SCANCODE_SEMICOLON, 0xF6) == "Semicolon");
	CHECK(NameOf(SDL_SCANCODE_UNKNOWN).empty());
}
