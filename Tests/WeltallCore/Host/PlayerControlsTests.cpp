#include "Host/PlayerControls.h"

#include <catch_amalgamated.hpp>

#include <initializer_list>
#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	using enum EGamepadControl;

	constexpr float Frame = 0.01f;
	constexpr uint16 Cross = FPadState::Bit(EPadButton::Cross);
	constexpr uint16 Up = FPadState::Bit(EPadButton::Up);

	FGamepadReading Holding(std::initializer_list<EGamepadControl> Controls)
	{
		FGamepadReading Reading;
		for (const EGamepadControl Control : Controls)
		{
			Reading.Buttons |= GamepadControlBit(Control);
		}
		return Reading;
	}

	FPlayedFrame Take(FPlayerControls& Controls, bool bSecondPort = false)
	{
		return Controls.TakeFrame(Frame, true, bSecondPort);
	}

	constexpr float PhoneAspect = 20.0f / 9.0f;

	/** Puts a finger on the touch pad's button, at the cross's or the stick's rim for a direction; what FingerDown answers. */
	bool Touch(FPlayerControls& Controls, uint64 Finger, EPadButton Button)
	{
		const FTouchPad Pad = FTouchPad::Standard(PhoneAspect);
		for (const FTouchControl& Control : Pad.Controls())
		{
			if (Control.Button == Button)
			{
				const float Above = Control.Kind == ETouchControlKind::Button ? 0.0f : Control.Radius;
				return Controls.FingerDown(Finger, Control.X / PhoneAspect, Control.Y - Above);
			}
		}
		return false;
	}

	/** Everything the Controls page would hear. */
	std::vector<FPressedKey> Heard(FPlayerControls& Controls)
	{
		std::vector<FPressedKey> Keys;
		while (std::optional<FPressedKey> Key = Controls.TakePressed())
		{
			Keys.push_back(std::move(*Key));
		}
		return Keys;
	}
}

TEST_CASE("The player's keys hold the buttons they are bound to, a tap within a frame for one frame", "[Host]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	CHECK(Take(Controls).Held == FPadState{});
	Controls.KeyChanged("E", true);
	Controls.KeyChanged("W", true);
	CHECK(Take(Controls).Held.Buttons == (Cross | Up));
	// A keyboard is a digital pad, whose directions are no stick's.
	CHECK(Take(Controls).Held.StickButtons == 0);
	CHECK_FALSE(Take(Controls).Held.bAnalog);
	// Another key of the same button holds it on.
	Controls.KeyChanged("Enter", true);
	Controls.KeyChanged("E", false);
	CHECK(Take(Controls).Held.Buttons == (Cross | Up));
	Controls.LoseFocus();
	CHECK(Take(Controls).Held.Buttons == 0);

	Controls.KeyChanged("E", true);
	Controls.KeyChanged("E", false);
	CHECK(Take(Controls).Held.Buttons == Cross);
	CHECK(Take(Controls).Held.Buttons == 0);
}

TEST_CASE("A gamepad is an analog pad: its buttons, its stick's tilt and the directions only the stick holds", "[Host]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	Controls.GamepadAdded(7, EButtonIconSet::Nintendo);
	FGamepadReading Reading = Holding({FaceBottom});
	Reading.LeftY = 1.0f;
	Reading.LeftX = 0.5f;
	Controls.GamepadMoved(7, Reading);
	FPadState Held = Take(Controls).Held;
	const uint16 UpRight = Up | FPadState::Bit(EPadButton::Right);
	CHECK(Held.Buttons == (Cross | UpRight));
	CHECK(Held.StickButtons == UpRight);
	CHECK(Held.StickX == 0xC0);
	CHECK(Held.StickY == 0);
	CHECK(Held.bAnalog);

	// The d-pad beside the stick makes a direction no longer the stick's alone.
	Reading.Buttons |= GamepadControlBit(DPadUp);
	Controls.GamepadMoved(7, Reading);
	CHECK(Take(Controls).Held.StickButtons == FPadState::Bit(EPadButton::Right));

	// A resting thumb's tilt is none, and a trigger is a button past its threshold.
	Reading = {};
	Reading.LeftX = 0.1f;
	Reading.LeftY = -0.1f;
	Reading.LeftTrigger = 0.5f;
	Controls.GamepadMoved(7, Reading);
	Held = Take(Controls).Held;
	CHECK(Held.StickX == FPadState::StickCentre);
	CHECK(Held.StickY == FPadState::StickCentre);
	CHECK(Held.Buttons == FPadState::Bit(EPadButton::L2));

	// The directions moved to the right stick take its tilt, up again the smaller byte.
	FControlBindings Right = FControlBindings::Defaults();
	Right.SetKeys(EControlAction::Up, {"Gamepad_RightStick_Up"});
	Controls.SetBindings(Right);
	Reading = {};
	Reading.RightY = 1.0f;
	Controls.GamepadMoved(7, Reading);
	Held = Take(Controls).Held;
	CHECK(Held.StickButtons == Up);
	CHECK(Held.StickY == 0);
}

TEST_CASE("The view follows the stick at its rates and the mouse by how far it moved", "[Host]")
{
	FControlBindings Bindings = FControlBindings::Defaults();
	FPlayerControls Controls(Bindings);
	Controls.GamepadAdded(1, EButtonIconSet::Xbox);
	FGamepadReading Reading;
	Reading.RightX = 1.0f;
	Reading.RightY = 1.0f;
	Controls.GamepadMoved(1, Reading);
	FFieldViewInput View = Take(Controls).View;
	CHECK(View.Turn == Catch::Approx(FFieldViewInput::TurnPerSecond * Frame));
	// Pushed forward the stick comes nearer, as the wheel turned forward does.
	CHECK(View.Zoom == Catch::Approx(FFieldViewInput::ZoomPerSecond * Frame));
	Reading.RightX = -0.7f;
	Reading.RightY = 0.0f;
	Controls.GamepadMoved(1, Reading);
	CHECK(Take(Controls).View.Turn == Catch::Approx(-0.5f * FFieldViewInput::TurnPerSecond * Frame));
	Reading.RightX = 0.39f;
	Controls.GamepadMoved(1, Reading);
	CHECK(Take(Controls).View.Turn == 0.0f);
	Controls.GamepadMoved(1, {});

	Controls.MouseMoved(10.0f, 4.0f);
	Controls.MouseMoved(-2.0f, 0.0f);
	Controls.WheelTurned(2.0f);
	View = Take(Controls).View;
	CHECK(View.Turn == Catch::Approx(8.0f * MouseDegreesPerCount(DefaultSensitivity)));
	CHECK(View.Zoom == Catch::Approx(0.25f));
	CHECK(View.Wheel == 2.0f);
	CHECK(View.Tilt == 0.0f);
	CHECK(Take(Controls).View.Turn == 0.0f);

	// The mouse moved away with a minus looks up; the view is put back once for each press.
	Bindings.Bind(EControlAction::ViewTilt, 0, "-MouseY");
	Controls.SetBindings(Bindings);
	Controls.MouseMoved(0.0f, 10.0f);
	Controls.KeyChanged("MiddleMouseButton", true);
	View = Take(Controls).View;
	CHECK(View.Tilt < 0.0f);
	CHECK(View.bReset);
	CHECK_FALSE(Take(Controls).View.bReset);

	// L1 and R1 zoom where the player has them so, unless the game has another use for them.
	Bindings.CameraButtons = ECameraButtons::Zoom;
	Controls.SetBindings(Bindings);
	Controls.KeyChanged("R", true);
	const FPlayedFrame Zoomed = Take(Controls);
	CHECK(Zoomed.View.Zoom == Catch::Approx(FFieldViewInput::ZoomPerSecond * Frame));
	CHECK(Zoomed.Held.ZoomButtons == FPadState::Bit(EPadButton::R1));
	CHECK(Controls.TakeFrame(Frame, false, false).View.Zoom == 0.0f);
}

TEST_CASE("The port's keys act once as they are pressed, a chord with its second button", "[Host]")
{
	FControlBindings Bindings = FControlBindings::Defaults();
	Bindings.Bind(EControlAction::SaveState, 1, "Gamepad_Special_Left+Gamepad_RightShoulder");
	FPlayerControls Controls(Bindings);
	Controls.KeyChanged("F5", true);
	CHECK(Take(Controls).PortKeys == std::vector{EControlAction::SaveState});
	CHECK(Take(Controls).PortKeys.empty());
	Controls.KeyChanged("F5", false);

	Controls.GamepadAdded(1, EButtonIconSet::Xbox);
	Controls.GamepadMoved(1, Holding({RightShoulder}));
	CHECK(Take(Controls).PortKeys.empty());
	// The other way round it is no chord, and both are the game's.
	Controls.GamepadMoved(1, Holding({RightShoulder, SpecialLeft}));
	CHECK(Take(Controls).Held.Buttons == (FPadState::Bit(EPadButton::R1) | FPadState::Bit(EPadButton::Select)));
	Controls.GamepadMoved(1, Holding({SpecialLeft}));
	Controls.GamepadMoved(1, Holding({RightShoulder, SpecialLeft}));
	const FPlayedFrame Chord = Take(Controls);
	CHECK(Chord.PortKeys == std::vector{EControlAction::SaveState});
	// The chord's second button is not the game's too.
	CHECK(Chord.Held.Buttons == FPadState::Bit(EPadButton::Select));
	Controls.GamepadMoved(1, Holding({SpecialLeft}));
	CHECK(Take(Controls).PortKeys.empty());
}

TEST_CASE("While the Controls page listens every key is heard, and none reaches the game before it is let go", "[Host]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	Controls.GamepadAdded(1, EButtonIconSet::PlayStation);
	Controls.Listen(true);
	Controls.KeyChanged("F5", true);
	Controls.MouseMoved(30.0f, 0.0f);
	Controls.MouseMoved(0.0f, 45.0f);
	Controls.WheelTurned(-1.0f);
	FGamepadReading Reading;
	Reading.RightY = 0.6f;
	Controls.GamepadMoved(1, Reading);
	Reading.RightY = 0.7f;
	Controls.GamepadMoved(1, Reading);
	const FPlayedFrame Listening = Take(Controls);
	CHECK(Listening.Held == FPadState{});
	CHECK(Listening.PortKeys.empty());
	CHECK(Heard(Controls) == std::vector<FPressedKey>{{"F5"}, {"MouseY", 1}, {"MouseWheelAxis", -1}, {"Gamepad_RightStick_Up"}, {"Gamepad_RightY", 1}});
	CHECK(Controls.LastFamily() == EInputFamily::Gamepad);
	CHECK(Controls.GamepadIcons() == EButtonIconSet::PlayStation);

	Controls.Listen(false);
	CHECK(Take(Controls).PortKeys.empty());
	Controls.KeyChanged("F5", false);
	Controls.KeyChanged("F5", true);
	CHECK(Take(Controls).PortKeys == std::vector{EControlAction::SaveState});
}

TEST_CASE("Listening for a shortcut hears a gamepad's button let go alone, or two held as a chord", "[Host]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	Controls.GamepadAdded(1, EButtonIconSet::Xbox);
	Controls.Listen(true, true);
	Controls.GamepadMoved(1, Holding({LeftThumb}));
	CHECK(Heard(Controls).empty());
	Controls.GamepadMoved(1, {});
	CHECK(Heard(Controls) == std::vector<FPressedKey>{{"Gamepad_LeftThumbstick"}});
	Controls.GamepadMoved(1, Holding({SpecialLeft}));
	Controls.GamepadMoved(1, Holding({SpecialLeft, FaceTop}));
	CHECK(Heard(Controls) == std::vector<FPressedKey>{{"Gamepad_Special_Left+Gamepad_FaceButton_Top"}});
	Controls.Listen(false);
	CHECK(Take(Controls).Held.Buttons == 0);
}

TEST_CASE("A key bound anew while it is held does nothing until it is let go; the others go on", "[Host]")
{
	FControlBindings Bindings = FControlBindings::Defaults();
	FPlayerControls Controls(Bindings);
	Controls.GamepadAdded(1, EButtonIconSet::Xbox);
	Controls.GamepadMoved(1, Holding({FaceRight, DPadUp}));
	Take(Controls);
	const uint32 Before = Controls.Revision();
	REQUIRE(Bindings.ChangeButtonLayout(EButtonLayout::CircleConfirms));
	Controls.SetBindings(Bindings);
	CHECK(Controls.Revision() != Before);
	CHECK(Take(Controls).Held.Buttons == Up);
	Controls.GamepadMoved(1, {});
	Controls.GamepadMoved(1, Holding({FaceRight}));
	CHECK(Take(Controls).Held.Buttons == Cross);
}

TEST_CASE("The buttons are shown as the device last used has them", "[Host]")
{
	FControlBindings Bindings = FControlBindings::Defaults();
	FPlayerControls Controls(Bindings);
	CHECK(Controls.Glyph(EPadButton::Cross).Set == EButtonIconSet::Keyboard);
	Controls.GamepadAdded(1, EButtonIconSet::PlayStation);
	CHECK(Controls.Glyph(EPadButton::Cross).Set == EButtonIconSet::Keyboard);
	const uint32 Before = Controls.Revision();
	Controls.GamepadMoved(1, Holding({FaceBottom}));
	CHECK(Controls.Revision() != Before);
	CHECK(Controls.Glyph(EPadButton::Cross) == FButtonGlyph{EButtonIconSet::PlayStation, "Gamepad_FaceButton_Bottom", "Cross"});
	Bindings.ControllerIcons = EControllerIcons::Xbox;
	Controls.SetBindings(Bindings);
	CHECK(Controls.Glyph(EPadButton::Cross).Icon == "A");
	const uint32 Shown = Controls.Revision();
	Controls.GamepadMoved(1, {});
	Controls.GamepadMoved(1, Holding({FaceTop}));
	CHECK(Controls.Revision() == Shown);
	Controls.WheelTurned(1.0f);
	CHECK(Controls.Glyph(EPadButton::Cross).Set == EButtonIconSet::Keyboard);
}

TEST_CASE("The gamepad in use pulled out leaves the game without its controller until the player uses another", "[Host]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	Controls.GamepadAdded(1, EButtonIconSet::Xbox);
	Controls.GamepadAdded(2, EButtonIconSet::Xbox);
	CHECK_FALSE(Take(Controls).Pads.bMotor);
	Controls.GamepadMoved(1, Holding({FaceBottom}));
	CHECK(Take(Controls).Pads.bMotor);
	CHECK(Controls.MotorGamepads()[0] == 1);
	Controls.GamepadRemoved(2);
	CHECK(Take(Controls).Pads.bConnected);
	Controls.GamepadRemoved(1);
	const FPlayedFrame Without = Take(Controls);
	CHECK_FALSE(Without.Pads.bConnected);
	CHECK_FALSE(Without.Pads.bMotor);
	CHECK(Without.Held.Buttons == 0);
	CHECK(Controls.MotorGamepads()[0] == 0);
	Controls.KeyChanged("K", true);
	CHECK(Take(Controls).Pads.bConnected);
}

TEST_CASE("Another gamepad pressed while the game reads its second port is the second player's until it stops", "[Host]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	Controls.GamepadAdded(1, EButtonIconSet::Xbox);
	Controls.GamepadAdded(2, EButtonIconSet::PlayStation);
	// Every gamepad is the first player's before that.
	Controls.GamepadMoved(2, Holding({FaceBottom}));
	CHECK(Take(Controls).Held.Buttons == Cross);
	Controls.GamepadMoved(2, {});
	Controls.GamepadMoved(1, Holding({DPadUp}));
	CHECK_FALSE(Take(Controls, true).Pads.bSecondConnected);

	FGamepadReading Second = Holding({FaceBottom});
	Second.LeftX = 1.0f;
	Controls.GamepadMoved(2, Second);
	const FPlayedFrame Both = Take(Controls, true);
	CHECK(Both.Held.Buttons == Up);
	CHECK(Both.Held.StickX == FPadState::StickCentre);
	CHECK(Both.Pads.bSecondConnected);
	CHECK(Both.Pads.SecondHeld.Buttons == (Cross | FPadState::Bit(EPadButton::Right)));
	CHECK(Both.Pads.SecondHeld.StickX == 0xFF);
	CHECK(Both.Pads.SecondHeld.bAnalog);
	CHECK(Controls.MotorGamepads() == std::array<uint32, 2>{1, 2});
	// The second player's presses change nothing of how the first's buttons are shown.
	CHECK(Controls.Glyph(EPadButton::Cross).Set == EButtonIconSet::Xbox);

	const FPlayedFrame After = Take(Controls);
	CHECK_FALSE(After.Pads.bSecondConnected);
	CHECK(After.Held.Buttons == (Cross | Up | FPadState::Bit(EPadButton::Right)));
	CHECK(Controls.MotorGamepads() == std::array<uint32, 2>{1, 0});
}

TEST_CASE("The touch pad is there while fingers play, and its buttons are the game's", "[Host]")
{
	FControlBindings Bindings = FControlBindings::Defaults();
	Bindings.Bind(EControlAction::SaveState, 1, "Gamepad_Special_Left+Gamepad_RightShoulder");
	FPlayerControls Controls(Bindings);
	Controls.FollowWindow(PhoneAspect);
	CHECK(Controls.ShownTouchPad() == nullptr);
	const uint32 Before = Controls.Revision();
	CHECK(Touch(Controls, 1, EPadButton::Cross));
	REQUIRE(Controls.ShownTouchPad() != nullptr);
	CHECK(Controls.Revision() != Before);
	CHECK(Controls.Glyph(EPadButton::Cross).Set == EButtonIconSet::PlayStation);
	CHECK(Controls.GamepadIcons() == EButtonIconSet::PlayStation);
	CHECK(Take(Controls).Held.Buttons == Cross);
	CHECK_FALSE(Take(Controls).Held.bAnalog);
	Controls.FingerLifted(1);
	Take(Controls);
	CHECK(Take(Controls).Held.Buttons == 0);
	// A tap within a frame is held for one.
	Touch(Controls, 1, EPadButton::Up);
	Controls.FingerLifted(1);
	CHECK(Take(Controls).Held.Buttons == Up);
	CHECK(Take(Controls).Held.Buttons == 0);
	// A finger beside the controls presses nothing, and the device does not answer it.
	CHECK_FALSE(Controls.FingerDown(1, 0.5f, 0.5f));

	// A chord is its second button's press, which is not the game's too.
	Touch(Controls, 2, EPadButton::Select);
	Touch(Controls, 3, EPadButton::R1);
	const FPlayedFrame Chord = Take(Controls);
	CHECK(Chord.PortKeys == std::vector{EControlAction::SaveState});
	CHECK(Chord.Held.Buttons == FPadState::Bit(EPadButton::Select));

	// Another device takes the pad away, and what was held on it.
	Controls.KeyChanged("W", true);
	CHECK(Controls.ShownTouchPad() == nullptr);
	CHECK(Take(Controls).Held.Buttons == Up);
	Controls.FingerMoved(2, 0.1f, 0.1f);
	CHECK(Take(Controls).Held.Buttons == Up);
	Controls.LoseFocus();

	Bindings.TouchMovement = ETouchMovement::Stick;
	Bindings.bTouchVibration = false;
	Controls.SetBindings(Bindings);
	CHECK_FALSE(Take(Controls).Held.bAnalog);
	CHECK_FALSE(Touch(Controls, 1, EPadButton::Up));
	const FPadState Held = Take(Controls).Held;
	CHECK(Held.Buttons == Up);
	CHECK(Held.StickButtons == Up);
	CHECK(Held.StickY == 0);
	CHECK(Held.bAnalog);
}

TEST_CASE("While the Controls page listens the touch pad is heard for chords alone, and plays nothing until it is let go", "[Host]")
{
	FPlayerControls Controls(FControlBindings::Defaults());
	Controls.FollowWindow(PhoneAspect);
	Controls.Listen(true, true);
	Touch(Controls, 1, EPadButton::Select);
	CHECK(Heard(Controls).empty());
	Touch(Controls, 2, EPadButton::Triangle);
	CHECK(Heard(Controls) == std::vector<FPressedKey>{{"Gamepad_Special_Left+Gamepad_FaceButton_Top"}});
	Controls.FingerLifted(2);
	CHECK(Take(Controls).Held.Buttons == 0);
	Controls.Listen(false);
	CHECK(Take(Controls).Held.Buttons == 0);
	Controls.FingerLifted(1);
	CHECK(Take(Controls).Held.Buttons == 0);
	Touch(Controls, 1, EPadButton::Cross);
	CHECK(Take(Controls).Held.Buttons == Cross);

	Controls.Listen(true);
	Touch(Controls, 2, EPadButton::Triangle);
	CHECK(Heard(Controls).empty());
}

TEST_CASE("A gamepad's controls and the names bindings give them agree both ways", "[Host]")
{
	for (int32 Index = 0; Index < GamepadControlCount; ++Index)
	{
		const EGamepadControl Control = static_cast<EGamepadControl>(Index);
		CHECK(GamepadControlNamed(GamepadControlName(Control)) == Control);
	}
	CHECK_FALSE(GamepadControlNamed("Gamepad_LeftX"));
	// Every key of a gamepad the defaults bind is one, or a stick's axis.
	const FControlBindings Bindings = FControlBindings::Defaults(EButtonLayout::Japan);
	for (int32 Index = 0; Index < ControlActionCount; ++Index)
	{
		const EControlAction Action = static_cast<EControlAction>(Index);
		for (const std::string& Key : Bindings.Keys(Action))
		{
			INFO(Key);
			CHECK((FamilyOfKey(Key) != EInputFamily::Gamepad || IsViewAxis(Action) || GamepadControlNamed(Key)));
		}
	}
}
