#include "Input/DeviceInput.h"

#include "Kit/KeyNames.h"
#include "Kit/Vibration.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_touch.h>

#include <algorithm>

namespace Weltall::Sdl
{
	namespace
	{
		struct FButtonControl
		{
			SDL_GamepadButton Button;
			EGamepadControl Control;
		};

		/** A DualShock 4's or DualSense's touchpad, pressed, is Select too, as PlayStation's own collections of the first console's games have it. */
		constexpr FButtonControl ButtonControls[] = {
			{SDL_GAMEPAD_BUTTON_SOUTH, EGamepadControl::FaceBottom},
			{SDL_GAMEPAD_BUTTON_EAST, EGamepadControl::FaceRight},
			{SDL_GAMEPAD_BUTTON_WEST, EGamepadControl::FaceLeft},
			{SDL_GAMEPAD_BUTTON_NORTH, EGamepadControl::FaceTop},
			{SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, EGamepadControl::LeftShoulder},
			{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, EGamepadControl::RightShoulder},
			{SDL_GAMEPAD_BUTTON_START, EGamepadControl::SpecialRight},
			{SDL_GAMEPAD_BUTTON_BACK, EGamepadControl::SpecialLeft},
			{SDL_GAMEPAD_BUTTON_TOUCHPAD, EGamepadControl::SpecialLeft},
			{SDL_GAMEPAD_BUTTON_LEFT_STICK, EGamepadControl::LeftThumb},
			{SDL_GAMEPAD_BUTTON_RIGHT_STICK, EGamepadControl::RightThumb},
			{SDL_GAMEPAD_BUTTON_DPAD_UP, EGamepadControl::DPadUp},
			{SDL_GAMEPAD_BUTTON_DPAD_DOWN, EGamepadControl::DPadDown},
			{SDL_GAMEPAD_BUTTON_DPAD_LEFT, EGamepadControl::DPadLeft},
			{SDL_GAMEPAD_BUTTON_DPAD_RIGHT, EGamepadControl::DPadRight},
		};

		/** The symbols printed on a gamepad: by its type, or where SDL knows none, its name. */
		EButtonIconSet IconsOf(SDL_Gamepad* Gamepad)
		{
			switch (SDL_GetGamepadType(Gamepad))
			{
			case SDL_GAMEPAD_TYPE_PS3:
			case SDL_GAMEPAD_TYPE_PS4:
			case SDL_GAMEPAD_TYPE_PS5:
				return EButtonIconSet::PlayStation;
			case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
			case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
			case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
			case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
				return EButtonIconSet::Nintendo;
			default:
				const char* Name = SDL_GetGamepadName(Gamepad);
				return IconSetOfDevice(true, Name != nullptr ? Name : "");
			}
		}

		/** An SDL axis, -32768 to 32767, from -1 to 1. */
		float AxisValue(Sint16 Value)
		{
			return std::max(static_cast<float>(Value) / 32767.0f, -1.0f);
		}
	}

	void FDeviceInput::HandleEvent(const SDL_Event& Event, bool bMouseHeld)
	{
		switch (Event.type)
		{
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
			if (const std::string_view Key = SdlKit::KeyName(Event.key); !Key.empty() && !Event.key.repeat)
			{
				Controls.KeyChanged(Key, Event.key.down);
			}
			break;
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
			if (const std::string_view Key = SdlKit::MouseButtonName(Event.button.button); !Key.empty() && Event.button.which != SDL_TOUCH_MOUSEID)
			{
				const uint32 Bit = SDL_BUTTON_MASK(Event.button.button);
				MouseButtons = Event.button.down ? MouseButtons | Bit : MouseButtons & ~Bit;
				Controls.KeyChanged(Key, Event.button.down);
			}
			break;
		case SDL_EVENT_MOUSE_MOTION:
			if (bMouseHeld && Event.motion.which != SDL_TOUCH_MOUSEID)
			{
				Controls.MouseMoved(Event.motion.xrel, -Event.motion.yrel);
			}
			break;
		case SDL_EVENT_MOUSE_WHEEL:
			Controls.WheelTurned(Event.wheel.y);
			break;
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			MouseButtons = 0;
			Controls.LoseFocus();
			break;
		case SDL_EVENT_GAMEPAD_ADDED:
			GamepadAdded(Event.gdevice);
			break;
		case SDL_EVENT_GAMEPAD_REMOVED:
			Opened.Close(Event.gdevice);
			std::erase_if(Gamepads, [&Event](const FGamepad& Gamepad) { return Gamepad.Id == Event.gdevice.which; });
			Controls.GamepadRemoved(Event.gdevice.which);
			break;
		case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
		case SDL_EVENT_GAMEPAD_BUTTON_UP:
			if (FGamepad* Gamepad = Find(Event.gbutton.which))
			{
				ButtonChanged(*Gamepad, Event.gbutton);
			}
			break;
		case SDL_EVENT_GAMEPAD_AXIS_MOTION:
			if (FGamepad* Gamepad = Find(Event.gaxis.which))
			{
				AxisMoved(*Gamepad, Event.gaxis);
			}
			break;
		case SDL_EVENT_FINGER_DOWN:
		case SDL_EVENT_FINGER_MOTION:
		case SDL_EVENT_FINGER_UP:
		case SDL_EVENT_FINGER_CANCELED:
			// A touchpad's fingers, which are touches too, point at nothing on the window: they move the mouse.
			if (Event.tfinger.touchID != SDL_MOUSE_TOUCHID && SDL_GetTouchDeviceType(Event.tfinger.touchID) == SDL_TOUCH_DEVICE_DIRECT)
			{
				Touched(Event.tfinger);
			}
			break;
		default:
			break;
		}
	}

	void FDeviceInput::RunMotors(const std::array<bool, 2>& Running)
	{
		const std::array<FPlayerControls::FGamepadId, 2> Ports = Controls.MotorGamepads();
		Opened.RunMotors({Running[0] ? Ports[0] : 0, Running[1] ? Ports[1] : 0});
	}

	void FDeviceInput::GamepadAdded(const SDL_GamepadDeviceEvent& Event)
	{
		if (SDL_Gamepad* Gamepad = Opened.Open(Event))
		{
			const char* Name = SDL_GetGamepadName(Gamepad);
			SDL_Log("A gamepad is there: %s", Name != nullptr ? Name : "without a name");
			Gamepads.push_back({Event.which, 0, {}});
			Controls.GamepadAdded(Event.which, IconsOf(Gamepad));
		}
	}

	void FDeviceInput::ButtonChanged(FGamepad& Gamepad, const SDL_GamepadButtonEvent& Event)
	{
		const uint32 Bit = 1u << Event.button;
		Gamepad.Buttons = Event.down ? Gamepad.Buttons | Bit : Gamepad.Buttons & ~Bit;
		Gamepad.Reading.Buttons = 0;
		for (const FButtonControl& Button : ButtonControls)
		{
			Gamepad.Reading.Buttons |= (Gamepad.Buttons & 1u << Button.Button) != 0 ? GamepadControlBit(Button.Control) : 0;
		}
		Controls.GamepadMoved(Gamepad.Id, Gamepad.Reading);
	}

	void FDeviceInput::AxisMoved(FGamepad& Gamepad, const SDL_GamepadAxisEvent& Event)
	{
		// SDL's vertical axes grow downward, the game's upward.
		const float Value = AxisValue(Event.value);
		FGamepadReading& Reading = Gamepad.Reading;
		switch (Event.axis)
		{
		case SDL_GAMEPAD_AXIS_LEFTX:
			Reading.LeftX = Value;
			break;
		case SDL_GAMEPAD_AXIS_LEFTY:
			Reading.LeftY = -Value;
			break;
		case SDL_GAMEPAD_AXIS_RIGHTX:
			Reading.RightX = Value;
			break;
		case SDL_GAMEPAD_AXIS_RIGHTY:
			Reading.RightY = -Value;
			break;
		case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
			Reading.LeftTrigger = Value;
			break;
		case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
			Reading.RightTrigger = Value;
			break;
		default:
			return;
		}
		Controls.GamepadMoved(Gamepad.Id, Reading);
	}

	void FDeviceInput::Touched(const SDL_TouchFingerEvent& Event)
	{
		if (Event.type == SDL_EVENT_FINGER_DOWN)
		{
			if (Controls.FingerDown(Event.fingerID, Event.x, Event.y))
			{
				SdlKit::VibrateForTouch();
			}
		}
		else if (Event.type == SDL_EVENT_FINGER_MOTION)
		{
			Controls.FingerMoved(Event.fingerID, Event.x, Event.y);
		}
		else
		{
			Controls.FingerLifted(Event.fingerID);
		}
	}

	FDeviceInput::FGamepad* FDeviceInput::Find(SDL_JoystickID Id)
	{
		const auto At = std::find_if(Gamepads.begin(), Gamepads.end(), [Id](const FGamepad& Gamepad) { return Gamepad.Id == Id; });
		return At != Gamepads.end() ? &*At : nullptr;
	}
}
