#include "Input/DeviceInput.h"

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>
#include <catch_amalgamated.hpp>

#include <array>
#include <vector>

using namespace Weltall;
using namespace Weltall::Sdl;

namespace
{
	constexpr float FrameSeconds = 1.0f / 60.0f;

	/** A gamepad SDL has like one plugged in, which the player's own beside it leave alone. */
	class FVirtualGamepad
	{
	public:
		FVirtualGamepad(FDeviceInput& InInput, SDL_GamepadType Type, const char* Name) : Input(InInput)
		{
			SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
			REQUIRE(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
			SDL_VirtualJoystickDesc Desc;
			SDL_INIT_INTERFACE(&Desc);
			Desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
			Desc.vendor_id = Type == SDL_GAMEPAD_TYPE_PS5 ? 0x054C : 0;
			Desc.product_id = Type == SDL_GAMEPAD_TYPE_PS5 ? 0x0CE6 : 0;
			Desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
			Desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
			Desc.button_mask = (1u << SDL_GAMEPAD_BUTTON_COUNT) - 1;
			Desc.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
			Desc.name = Name;
			Desc.userdata = this;
			Desc.Rumble = [](void* Self, Uint16 Low, Uint16 High)
			{
				static_cast<FVirtualGamepad*>(Self)->Rumbled.push_back({Low, High});
				return true;
			};
			Id = SDL_AttachVirtualJoystick(&Desc);
			REQUIRE(Id != 0);
			// Opened besides the game, to be moved from here.
			Joystick = SDL_OpenJoystick(Id);
			REQUIRE(Joystick != nullptr);
			// SDL takes a trigger's whole axis, let go at its low end.
			Push(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
			Push(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
		}

		~FVirtualGamepad()
		{
			SDL_CloseJoystick(Joystick);
			SDL_DetachVirtualJoystick(Id);
			Settle();
			SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
		}

		void Press(SDL_GamepadButton Button, bool bDown = true)
		{
			SDL_SetJoystickVirtualButton(Joystick, Button, bDown);
			Settle();
		}

		void Push(SDL_GamepadAxis Axis, Sint16 Value)
		{
			SDL_SetJoystickVirtualAxis(Joystick, Axis, Value);
			Settle();
		}

		void PullOut()
		{
			SDL_DetachVirtualJoystick(Id);
			Settle();
		}

		/** What its motors were told, the low and the high one's strength. */
		std::vector<std::array<Uint16, 2>> Rumbled;

	private:
		/** The game hears what SDL says of this gamepad alone. */
		void Settle()
		{
			SDL_UpdateJoysticks();
			SDL_Event Event;
			while (SDL_PollEvent(&Event))
			{
				const bool bGamepad = Event.type >= SDL_EVENT_GAMEPAD_AXIS_MOTION && Event.type <= SDL_EVENT_GAMEPAD_REMOVED;
				if (bGamepad && Event.gdevice.which == Id)
				{
					Input.HandleEvent(Event, false);
				}
			}
		}

		FDeviceInput& Input;
		SDL_JoystickID Id = 0;
		SDL_Joystick* Joystick = nullptr;
	};

	FPadState Held(FPlayerControls& Controls)
	{
		return Controls.TakeFrame(FrameSeconds, false, false).Held;
	}
}

TEST_CASE("Every button and stick of a gamepad reaches the game", "[DeviceInput]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	FDeviceInput Input(Controls);
	FVirtualGamepad Gamepad(Input, SDL_GAMEPAD_TYPE_XBOXONE, "Xbox One Controller");
	Held(Controls);

	constexpr std::pair<SDL_GamepadButton, EPadButton> Buttons[] = {
		{SDL_GAMEPAD_BUTTON_SOUTH, EPadButton::Cross}, {SDL_GAMEPAD_BUTTON_EAST, EPadButton::Circle}, {SDL_GAMEPAD_BUTTON_WEST, EPadButton::Square},
		{SDL_GAMEPAD_BUTTON_NORTH, EPadButton::Triangle}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, EPadButton::L1},
		{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, EPadButton::R1}, {SDL_GAMEPAD_BUTTON_START, EPadButton::Start}, {SDL_GAMEPAD_BUTTON_BACK, EPadButton::Select},
		{SDL_GAMEPAD_BUTTON_TOUCHPAD, EPadButton::Select}, {SDL_GAMEPAD_BUTTON_DPAD_UP, EPadButton::Up}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, EPadButton::Down},
		{SDL_GAMEPAD_BUTTON_DPAD_LEFT, EPadButton::Left}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, EPadButton::Right}};
	for (const auto& [Pressed, Button] : Buttons)
	{
		CAPTURE(SDL_GetGamepadStringForButton(Pressed));
		Gamepad.Press(Pressed);
		CHECK(Held(Controls).Buttons == FPadState::Bit(Button));
		Gamepad.Press(Pressed, false);
		CHECK(Held(Controls).Buttons == 0);
	}

	Gamepad.Push(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MAX);
	CHECK(Held(Controls).Buttons == FPadState::Bit(EPadButton::L2));
	Gamepad.Push(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
	Gamepad.Push(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MAX);
	CHECK(Held(Controls).Buttons == FPadState::Bit(EPadButton::R2));
	Gamepad.Push(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);

	// Up is up on both sticks.
	Gamepad.Push(SDL_GAMEPAD_AXIS_LEFTY, SDL_JOYSTICK_AXIS_MIN);
	const FPadState Walking = Held(Controls);
	CHECK(Walking.Buttons == FPadState::Bit(EPadButton::Up));
	CHECK(Walking.StickY == 0);
	CHECK(Walking.bAnalog);
	Gamepad.Push(SDL_GAMEPAD_AXIS_LEFTY, 0);
	Gamepad.Push(SDL_GAMEPAD_AXIS_RIGHTY, SDL_JOYSTICK_AXIS_MIN);
	Gamepad.Push(SDL_GAMEPAD_AXIS_RIGHTX, SDL_JOYSTICK_AXIS_MAX);
	const FPlayedFrame Looking = Controls.TakeFrame(FrameSeconds, false, false);
	CHECK(Looking.Held.Buttons == 0);
	CHECK(Looking.View.Zoom > 0.0f);
	CHECK(Looking.View.Turn > 0.0f);
}

TEST_CASE("The game's motor runs the gamepad's small one until it is stopped", "[DeviceInput]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	FDeviceInput Input(Controls);
	FVirtualGamepad Gamepad(Input, SDL_GAMEPAD_TYPE_XBOXONE, "Xbox One Controller");
	Gamepad.Press(SDL_GAMEPAD_BUTTON_SOUTH);
	Held(Controls);

	Input.RunMotors({});
	CHECK(Gamepad.Rumbled.empty());
	Input.RunMotors({true, false});
	REQUIRE_FALSE(Gamepad.Rumbled.empty());
	CHECK(Gamepad.Rumbled.back() == std::array<Uint16, 2>{0, 0xFFFF});
	Input.RunMotors({});
	CHECK(Gamepad.Rumbled.back() == std::array<Uint16, 2>{0, 0});
}

TEST_CASE("The buttons are shown as the gamepad in use has them, and one pulled out is missed", "[DeviceInput]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	FDeviceInput Input(Controls);
	{
		FVirtualGamepad Gamepad(Input, SDL_GAMEPAD_TYPE_PS5, "DualSense Wireless Controller");
		Gamepad.Press(SDL_GAMEPAD_BUTTON_SOUTH);
		CHECK(Controls.GamepadIcons() == EButtonIconSet::PlayStation);
		CHECK(Controls.LastFamily() == EInputFamily::Gamepad);
		CHECK(Controls.TakeFrame(FrameSeconds, false, false).Pads.bConnected);
		Gamepad.PullOut();
		CHECK_FALSE(Controls.TakeFrame(FrameSeconds, false, false).Pads.bConnected);
	}
	FVirtualGamepad Other(Input, SDL_GAMEPAD_TYPE_XBOXONE, "Xbox One Controller");
	Other.Press(SDL_GAMEPAD_BUTTON_SOUTH);
	CHECK(Controls.GamepadIcons() == EButtonIconSet::Xbox);
	CHECK(Controls.TakeFrame(FrameSeconds, false, false).Pads.bConnected);
}
