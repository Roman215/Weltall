#include "Input/TextTyping.h"

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

namespace Weltall::Sdl
{
	void FTextTyping::Follow(SDL_Window* Window)
	{
		const uint32 Asked = Typed.IsAsked() ? Typed.Asked() : 0;
		if (Asked == Taken)
		{
			return;
		}
		Taken = Asked;
		if (Asked == 0)
		{
			SDL_StopTextInput(Window);
			return;
		}
		// Begun anew for each text without a stop between: the keyboard on the screen stays, and takes the new text's kind.
		const SDL_PropertiesID Kind = SDL_CreateProperties();
		SDL_SetNumberProperty(Kind, SDL_PROP_TEXTINPUT_TYPE_NUMBER, Typed.IsSecret() ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : SDL_TEXTINPUT_TYPE_TEXT_USERNAME);
		SDL_SetNumberProperty(Kind, SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER, SDL_CAPITALIZE_NONE);
		SDL_SetBooleanProperty(Kind, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
		SDL_SetBooleanProperty(Kind, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
		if (!SDL_StartTextInputWithProperties(Window, Kind))
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "No text can be typed: %s", SDL_GetError());
		}
		SDL_DestroyProperties(Kind);
	}

	bool FTextTyping::HandleEvent(const SDL_Event& Event)
	{
		if (!Typed.IsAsked())
		{
			return false;
		}
		switch (Event.type)
		{
		case SDL_EVENT_TEXT_INPUT:
			Typed.Add(Event.text.text);
			break;
		case SDL_EVENT_KEY_DOWN:
			if (Event.key.scancode == SDL_SCANCODE_BACKSPACE)
			{
				Typed.Erase();
			}
			// Without Alt: the two together type a letter of some keyboards.
			else if (Event.key.key == SDLK_V && (Event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0 && (Event.key.mod & SDL_KMOD_ALT) == 0)
			{
				if (char* const Copied = SDL_GetClipboardText())
				{
					Typed.Add(Copied);
					SDL_free(Copied);
				}
			}
			break;
		case SDL_EVENT_FINGER_DOWN:
			Typed.Close(ETypingEnd::Cancelled);
			return true;
		default:
			break;
		}
		return false;
	}
}
