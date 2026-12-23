#pragma once

#include "Foundation/Types.h"
#include "Host/PlayerControls.h"
#include "Kit/Gamepads.h"

#include <SDL3/SDL_events.h>

#include <array>
#include <vector>

namespace Weltall::Sdl
{
	/** The player's keyboard, mouse, gamepads and touch screen, as SDL reports them, told to the game's controls; and the gamepads' motors. */
	class FDeviceInput
	{
	public:
		/** Controls must outlive it. */
		explicit FDeviceInput(FPlayerControls& InControls) : Controls(InControls) {}

		/** bMouseHeld: the window holds the mouse, whose movement is then the player's for the game. */
		void HandleEvent(const SDL_Event& Event, bool bMouseHeld);

		/** Each port's motor on or off, on the gamepads that fill the ports. */
		void RunMotors(const std::array<bool, 2>& Running);

		/** Whether a button of the mouse is held. */
		bool IsMouseButtonHeld() const { return MouseButtons != 0; }

	private:
		struct FGamepad
		{
			SDL_JoystickID Id = 0;
			/** The buttons held, a bit for each SDL_GamepadButton. */
			uint32 Buttons = 0;
			FGamepadReading Reading;
		};

		void GamepadAdded(const SDL_GamepadDeviceEvent& Event);
		void ButtonChanged(FGamepad& Gamepad, const SDL_GamepadButtonEvent& Event);
		void AxisMoved(FGamepad& Gamepad, const SDL_GamepadAxisEvent& Event);
		void Touched(const SDL_TouchFingerEvent& Event);
		FGamepad* Find(SDL_JoystickID Id);

		FPlayerControls& Controls;
		SdlKit::FGamepads Opened;
		std::vector<FGamepad> Gamepads;
		uint32 MouseButtons = 0;
	};
}
