#include "Kit/Gamepads.h"

#include <algorithm>

namespace SdlKit
{
	namespace
	{
		/** A motor runs this long after the last frame that has it running. */
		constexpr Uint32 MotorMilliseconds = 500;
	}

	FGamepads::~FGamepads()
	{
		for (const FOpen& Open : Opened)
		{
			SDL_CloseGamepad(Open.Gamepad);
		}
	}

	SDL_Gamepad* FGamepads::Open(const SDL_GamepadDeviceEvent& Event)
	{
		if (std::any_of(Opened.begin(), Opened.end(), [&Event](const FOpen& Open) { return Open.Id == Event.which; }))
		{
			return nullptr;
		}
		SDL_Gamepad* Gamepad = SDL_OpenGamepad(Event.which);
		if (Gamepad != nullptr)
		{
			Opened.push_back({Gamepad, Event.which});
		}
		return Gamepad;
	}

	void FGamepads::Close(const SDL_GamepadDeviceEvent& Event)
	{
		const auto Gone = std::find_if(Opened.begin(), Opened.end(), [&Event](const FOpen& Open) { return Open.Id == Event.which; });
		if (Gone != Opened.end())
		{
			SDL_CloseGamepad(Gone->Gamepad);
			Opened.erase(Gone);
		}
	}

	void FGamepads::RunMotors(const std::vector<SDL_JoystickID>& Running)
	{
		for (FOpen& Open : Opened)
		{
			const bool bRuns = std::find(Running.begin(), Running.end(), Open.Id) != Running.end();
			if (bRuns || Open.bRuns)
			{
				// The high-frequency motor is the small one of the two.
				SDL_RumbleGamepad(Open.Gamepad, 0, bRuns ? SDL_MAX_UINT16 : 0, MotorMilliseconds);
			}
			Open.bRuns = bRuns;
		}
	}
}
