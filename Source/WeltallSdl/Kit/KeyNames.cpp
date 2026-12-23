#include "Kit/KeyNames.h"

namespace SdlKit
{
	namespace
	{
		constexpr std::string_view Letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

		struct FNamedCharacter
		{
			SDL_Keycode Character;
			std::string_view Name;
		};

		constexpr FNamedCharacter NamedCharacters[] = {
			{'0', "Zero"}, {'1', "One"}, {'2', "Two"}, {'3', "Three"}, {'4', "Four"}, {'5', "Five"}, {'6', "Six"}, {'7', "Seven"}, {'8', "Eight"},
			{'9', "Nine"}, {'-', "Hyphen"}, {'=', "Equals"}, {'[', "LeftBracket"}, {']', "RightBracket"}, {'\\', "Backslash"}, {';', "Semicolon"},
			{'\'', "Apostrophe"}, {'`', "Tilde"}, {',', "Comma"}, {'.', "Period"}, {'/', "Slash"}, {'"', "Quote"}, {'(', "LeftParantheses"},
			{')', "RightParantheses"}, {'&', "Ampersand"}, {'*', "Asterix"}, {'^', "Caret"}, {'$', "Dollar"}, {'!', "Exclamation"}, {':', "Colon"},
			{0xE0, "A_AccentGrave"}, {0xE8, "E_AccentGrave"}, {0xE9, "E_AccentAigu"}, {0xE7, "C_Cedille"}, {0xA7, "Section"},
		};

		struct FNamedKey
		{
			SDL_Scancode Scancode;
			std::string_view Name;
		};

		/** The last ones are the signs' places on the American layout, for a layout whose characters there have no name. */
		constexpr FNamedKey NamedKeys[] = {
			{SDL_SCANCODE_RETURN, "Enter"}, {SDL_SCANCODE_KP_ENTER, "Enter"}, {SDL_SCANCODE_ESCAPE, "Escape"}, {SDL_SCANCODE_BACKSPACE, "BackSpace"},
			{SDL_SCANCODE_TAB, "Tab"}, {SDL_SCANCODE_SPACE, "SpaceBar"}, {SDL_SCANCODE_CAPSLOCK, "CapsLock"}, {SDL_SCANCODE_F1, "F1"},
			{SDL_SCANCODE_F2, "F2"}, {SDL_SCANCODE_F3, "F3"}, {SDL_SCANCODE_F4, "F4"}, {SDL_SCANCODE_F5, "F5"}, {SDL_SCANCODE_F6, "F6"},
			{SDL_SCANCODE_F7, "F7"}, {SDL_SCANCODE_F8, "F8"}, {SDL_SCANCODE_F9, "F9"}, {SDL_SCANCODE_F10, "F10"}, {SDL_SCANCODE_F11, "F11"},
			{SDL_SCANCODE_F12, "F12"}, {SDL_SCANCODE_PAUSE, "Pause"}, {SDL_SCANCODE_SCROLLLOCK, "ScrollLock"}, {SDL_SCANCODE_INSERT, "Insert"},
			{SDL_SCANCODE_HOME, "Home"}, {SDL_SCANCODE_PAGEUP, "PageUp"}, {SDL_SCANCODE_DELETE, "Delete"}, {SDL_SCANCODE_END, "End"},
			{SDL_SCANCODE_PAGEDOWN, "PageDown"}, {SDL_SCANCODE_RIGHT, "Right"}, {SDL_SCANCODE_LEFT, "Left"}, {SDL_SCANCODE_DOWN, "Down"},
			{SDL_SCANCODE_UP, "Up"}, {SDL_SCANCODE_NUMLOCKCLEAR, "NumLock"}, {SDL_SCANCODE_KP_DIVIDE, "Divide"}, {SDL_SCANCODE_KP_MULTIPLY, "Multiply"},
			{SDL_SCANCODE_KP_MINUS, "Subtract"}, {SDL_SCANCODE_KP_PLUS, "Add"}, {SDL_SCANCODE_KP_PERIOD, "Decimal"}, {SDL_SCANCODE_KP_0, "NumPadZero"},
			{SDL_SCANCODE_KP_1, "NumPadOne"}, {SDL_SCANCODE_KP_2, "NumPadTwo"}, {SDL_SCANCODE_KP_3, "NumPadThree"}, {SDL_SCANCODE_KP_4, "NumPadFour"},
			{SDL_SCANCODE_KP_5, "NumPadFive"}, {SDL_SCANCODE_KP_6, "NumPadSix"}, {SDL_SCANCODE_KP_7, "NumPadSeven"}, {SDL_SCANCODE_KP_8, "NumPadEight"},
			{SDL_SCANCODE_KP_9, "NumPadNine"}, {SDL_SCANCODE_LSHIFT, "LeftShift"}, {SDL_SCANCODE_RSHIFT, "RightShift"},
			{SDL_SCANCODE_LCTRL, "LeftControl"}, {SDL_SCANCODE_RCTRL, "RightControl"}, {SDL_SCANCODE_LALT, "LeftAlt"},
			{SDL_SCANCODE_RALT, "RightAlt"}, {SDL_SCANCODE_LGUI, "LeftCommand"}, {SDL_SCANCODE_RGUI, "RightCommand"},
			{SDL_SCANCODE_MINUS, "Hyphen"}, {SDL_SCANCODE_EQUALS, "Equals"}, {SDL_SCANCODE_LEFTBRACKET, "LeftBracket"},
			{SDL_SCANCODE_RIGHTBRACKET, "RightBracket"}, {SDL_SCANCODE_BACKSLASH, "Backslash"}, {SDL_SCANCODE_SEMICOLON, "Semicolon"},
			{SDL_SCANCODE_APOSTROPHE, "Apostrophe"}, {SDL_SCANCODE_GRAVE, "Tilde"}, {SDL_SCANCODE_COMMA, "Comma"}, {SDL_SCANCODE_PERIOD, "Period"},
			{SDL_SCANCODE_SLASH, "Slash"},
		};
	}

	std::string_view KeyName(const SDL_KeyboardEvent& Event)
	{
		if (Event.key >= SDLK_A && Event.key <= SDLK_Z)
		{
			return Letters.substr(Event.key - SDLK_A, 1);
		}
		for (const FNamedCharacter& Character : NamedCharacters)
		{
			if (Character.Character == Event.key)
			{
				return Character.Name;
			}
		}
		for (const FNamedKey& Key : NamedKeys)
		{
			if (Key.Scancode == Event.scancode)
			{
				return Key.Name;
			}
		}
		return {};
	}

	std::string_view MouseButtonName(Uint8 Button)
	{
		switch (Button)
		{
		case SDL_BUTTON_LEFT:
			return "LeftMouseButton";
		case SDL_BUTTON_MIDDLE:
			return "MiddleMouseButton";
		case SDL_BUTTON_RIGHT:
			return "RightMouseButton";
		case SDL_BUTTON_X1:
			return "ThumbMouseButton";
		case SDL_BUTTON_X2:
			return "ThumbMouseButton2";
		default:
			return {};
		}
	}
}
