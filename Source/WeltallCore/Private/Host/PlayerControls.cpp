#include "Host/PlayerControls.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Weltall
{
	namespace
	{
		/** A stick's travel the player's resting thumb does not reach. */
		constexpr float StickDeadZone = 0.2f;
		/** How far a wheel's notch zooms the view (halvings of the distance). */
		constexpr float ZoomPerWheelNotch = 0.125f;
		/** How far a stick is pushed, and how far the mouse travels (in its counts), before it is heard as moved. */
		constexpr float StickPushed = 0.5f;
		constexpr float StickBack = 0.25f;
		constexpr float MouseTravel = 40.0f;

		constexpr std::string_view MouseX = "MouseX";
		constexpr std::string_view MouseY = "MouseY";
		constexpr std::string_view MouseWheel = "MouseWheelAxis";

		constexpr std::array<std::string_view, 4> StickAxes{"Gamepad_LeftX", "Gamepad_LeftY", "Gamepad_RightX", "Gamepad_RightY"};

		constexpr uint16 Directions = FPadState::Bit(EPadButton::Up) | FPadState::Bit(EPadButton::Down) | FPadState::Bit(EPadButton::Left)
			| FPadState::Bit(EPadButton::Right);

		/** Where a gamepad's stick axes stand, in StickAxes' order, up and right positive. */
		std::array<float, 4> SticksOf(const FGamepadReading& Reading)
		{
			return {Reading.LeftX, Reading.LeftY, Reading.RightX, Reading.RightY};
		}

		/** An axis past the view's dead zone, from there on 0 to 1 each way. */
		float PastDeadZone(float Value)
		{
			const float Past = std::max(std::abs(Value) - ViewStickDeadZone, 0.0f) / (1.0f - ViewStickDeadZone);
			return std::copysign(std::min(Past, 1.0f), Value);
		}

		/** An axis from -1 to 1 as a report's byte, 0 to 0xFF with 0x80 its centre. */
		uint8 ReportByte(float Value)
		{
			return static_cast<uint8>(std::clamp(static_cast<int32>(std::floor(FPadState::StickCentre + Value * 128.0f)), 0, 0xFF));
		}

		/** The stick a key belongs to: 1 the left, 2 the right, 0 none. */
		int32 StickOfKey(std::string_view Key)
		{
			if (Key.starts_with("Gamepad_LeftStick_") || Key == StickAxes[0] || Key == StickAxes[1])
			{
				return 1;
			}
			return Key.starts_with("Gamepad_RightStick_") || Key == StickAxes[2] || Key == StickAxes[3] ? 2 : 0;
		}

		uint32 PortKeyBit(EControlAction Action)
		{
			return 1u << (static_cast<uint32>(Action) - static_cast<uint32>(EControlAction::SaveState));
		}

		/** The action a key is bound to, in either direction. */
		std::optional<EControlAction> ActionOfKey(const FControlBindings& Bindings, std::string_view Key)
		{
			const std::optional<FBoundPlace> Place = Bindings.Find(Key);
			return Place ? std::optional(Place->Action) : std::nullopt;
		}
	}

	FPlayerControls::FPlayerControls(const FControlBindings& InBindings)
	{
		SetBindings(InBindings);
	}

	void FPlayerControls::SetBindings(const FControlBindings& InBindings)
	{
		if (!Bound.empty() && InBindings == Bindings)
		{
			return;
		}
		const auto IsMoved = [&](std::string_view Key) { return ActionOfKey(Bindings, Key) != ActionOfKey(InBindings, Key); };
		for (FKeyState& Key : Keys)
		{
			Key.bSpent = Key.bSpent || IsMoved(Key.Key);
		}
		for (FGamepad& Gamepad : Gamepads)
		{
			for (uint32 Held = Gamepad.Held(); Held != 0; Held &= Held - 1)
			{
				const uint32 Control = static_cast<uint32>(std::countr_zero(Held));
				Gamepad.Spent |= IsMoved(GamepadControlName(static_cast<EGamepadControl>(Control))) ? 1u << Control : 0;
			}
		}
		for (uint32 Held = Touch.HeldButtons(); Held != 0; Held &= Held - 1)
		{
			const EPadButton Button = static_cast<EPadButton>(std::countr_zero(Held));
			Touch.SuppressButtons(IsMoved(Touch.KeyOf(Button)) ? FPadState::Bit(Button) : 0);
		}

		Bindings = InBindings;
		FollowWindow(Touch.Aspect());
		Bound.clear();
		DirectionStick = 0;
		for (int32 Index = 0; Index < ControlActionCount; ++Index)
		{
			const EControlAction Action = static_cast<EControlAction>(Index);
			for (const std::string& Binding : Bindings.Keys(Action))
			{
				if (ControllerChordOf(Binding))
				{
					continue;
				}
				FBoundKey Key;
				Key.Action = Action;
				Key.Key = BoundKeyName(Binding);
				Key.Control = GamepadControlNamed(Key.Key);
				Key.Stick = StickOfKey(Key.Key);
				Key.bNegated = IsNegatedBinding(Binding);
				if (DirectionStick == 0 && Action <= EControlAction::Right)
				{
					DirectionStick = Key.Stick;
				}
				Bound.push_back(std::move(Key));
			}
		}
		++Changes;
	}

	void FPlayerControls::KeyChanged(std::string_view Key, bool bDown)
	{
		auto At = std::find_if(Keys.begin(), Keys.end(), [Key](const FKeyState& State) { return State.Key == Key; });
		if (!bDown)
		{
			if (At != Keys.end())
			{
				At->bDown = false;
				if (!At->bFresh || At->bSpent)
				{
					Keys.erase(At);
				}
			}
			return;
		}
		if (At == Keys.end())
		{
			At = Keys.insert(Keys.end(), {std::string(Key)});
		}
		else if (At->bDown)
		{
			return;
		}
		At->bDown = true;
		At->bFresh = true;
		At->bSpent = false;
		Use(nullptr);
		Hear(Key, 0);
	}

	void FPlayerControls::MouseMoved(float Right, float Away)
	{
		MouseRight += Right;
		MouseAway += Away;
		if (!bListening)
		{
			return;
		}
		TravelRight += Right;
		TravelAway += Away;
		if (std::max(std::abs(TravelRight), std::abs(TravelAway)) >= MouseTravel)
		{
			const bool bAcross = std::abs(TravelRight) >= std::abs(TravelAway);
			Hear(bAcross ? MouseX : MouseY, (bAcross ? TravelRight : TravelAway) > 0.0f ? 1 : -1);
			TravelRight = 0.0f;
			TravelAway = 0.0f;
		}
	}

	void FPlayerControls::WheelTurned(float Forward)
	{
		if (Forward == 0.0f)
		{
			return;
		}
		WheelForward += Forward;
		Use(nullptr);
		Hear(MouseWheel, Forward > 0.0f ? 1 : -1);
	}

	void FPlayerControls::LoseFocus()
	{
		Keys.clear();
		ForgetTouches();
		Pending.reset();
		ChordsPressed = 0;
		MouseRight = 0.0f;
		MouseAway = 0.0f;
		WheelForward = 0.0f;
	}

	void FPlayerControls::GamepadAdded(FGamepadId Id, EButtonIconSet Icons)
	{
		if (Find(Id) == nullptr)
		{
			FGamepad Gamepad;
			Gamepad.Id = Id;
			Gamepad.Icons = Icons;
			Gamepads.push_back(Gamepad);
			bHasController = true;
		}
	}

	void FPlayerControls::GamepadRemoved(FGamepadId Id)
	{
		std::erase_if(Gamepads, [Id](const FGamepad& Gamepad) { return Gamepad.Id == Id; });
		if (Id == LastGamepad)
		{
			// The controller the game was played with is pulled out, which the game waits for.
			bHasController = bHasController && !bUsingGamepad;
			LastGamepad = 0;
		}
		First = Id == First ? 0 : First;
		Second = Id == Second ? 0 : Second;
		if (Pending && Pending->first == Id)
		{
			Pending.reset();
		}
	}

	void FPlayerControls::GamepadMoved(FGamepadId Id, const FGamepadReading& Reading)
	{
		FGamepad* Gamepad = Find(Id);
		if (Gamepad == nullptr)
		{
			return;
		}
		Gamepad->Reading = Reading;
		const uint32 Now = HeldGamepadControls(Reading);
		const uint32 Pressed = Now & ~Gamepad->Down;
		const uint32 Released = Gamepad->Down & ~Now;
		// What was held for nothing is held for nothing to its end; a tap is not.
		Gamepad->Fresh &= ~(Released & Gamepad->Spent);
		Gamepad->Spent &= Now;
		Gamepad->Down &= Now;
		if (Pressed != 0 && bSecondRead && Second == 0 && Id != First)
		{
			Second = Id;
			if (Pending && Pending->first == Id)
			{
				Pending.reset();
			}
		}
		if (Id == Second)
		{
			Gamepad->Down = Now;
			Gamepad->Fresh |= Pressed;
			return;
		}
		for (uint32 Remaining = Pressed; Remaining != 0; Remaining &= Remaining - 1)
		{
			ControlPressed(*Gamepad, static_cast<EGamepadControl>(std::countr_zero(Remaining)));
		}
		if (Pending && Pending->first == Id && (Now & GamepadControlBit(Pending->second)) == 0)
		{
			Hear(GamepadControlName(Pending->second), 0);
			Pending.reset();
		}
		HearSticks(*Gamepad);
	}

	void FPlayerControls::ControlPressed(FGamepad& Gamepad, EGamepadControl Control)
	{
		const uint32 Bit = GamepadControlBit(Control);
		Use(&Gamepad);
		const bool bChord = !bListening && TriggerChord(Gamepad.Down & ~Gamepad.Spent, Control);
		Gamepad.Down |= Bit;
		if (bChord)
		{
			Gamepad.Spent |= Bit;
			return;
		}
		Gamepad.Fresh |= Bit;
		if (!bListening || !bHearsChords)
		{
			Hear(GamepadControlName(Control), 0);
		}
		else if (!Pending)
		{
			Pending.emplace(Gamepad.Id, Control);
		}
		else if (Pending->first == Gamepad.Id)
		{
			Hear(std::string(GamepadControlName(Pending->second)) + "+" + std::string(GamepadControlName(Control)), 0);
			Pending.reset();
		}
	}

	void FPlayerControls::UseTouch()
	{
		const EButtonIconSet Before = ShownIcons();
		bHasController = true;
		bUsingGamepad = false;
		bUsingTouch = true;
		IconsMayChange(Before);
	}

	void FPlayerControls::FollowWindow(float Aspect)
	{
		if (Aspect > 0.0f && Touch.Follow(Aspect, Bindings.TouchMovement))
		{
			TouchPending = 0;
		}
	}

	bool FPlayerControls::FingerDown(uint64 Finger, float X, float Y)
	{
		UseTouch();
		const uint16 Before = Touch.HeldButtons();
		const bool bOnControl = Touch.Press(Finger, X * Touch.Aspect(), Y);
		TouchChanged(Before);
		return bOnControl && Bindings.bTouchVibration;
	}

	void FPlayerControls::FingerMoved(uint64 Finger, float X, float Y)
	{
		const uint16 Before = Touch.HeldButtons();
		Touch.Move(Finger, X * Touch.Aspect(), Y);
		TouchChanged(Before);
	}

	void FPlayerControls::FingerLifted(uint64 Finger)
	{
		const uint16 Before = Touch.HeldButtons();
		Touch.Release(Finger);
		TouchChanged(Before);
	}

	void FPlayerControls::TouchChanged(uint16 Before)
	{
		const uint16 Held = Touch.HeldButtons();
		const uint16 Pressed = static_cast<uint16>(Held & ~Before);
		const uint16 StillHeld = Touch.Unsuppressed(static_cast<uint16>(Before & Held));
		TouchPending &= StillHeld;
		// A diagonal presses two directions at once, so it has no ordered trigger.
		if (!std::has_single_bit(Pressed))
		{
			return;
		}
		const EGamepadControl Trigger = static_cast<EGamepadControl>(std::countr_zero(TouchedControls(Pressed)));
		if (!bListening)
		{
			if (TriggerChord(TouchedControls(StillHeld), Trigger))
			{
				Touch.SuppressButtons(Pressed);
			}
		}
		else if (bHearsChords && TouchPending != 0)
		{
			// The pad's own buttons are the gamepad's as they are bound: only a chord of them is there to be heard.
			const EGamepadControl Modifier = static_cast<EGamepadControl>(std::countr_zero(TouchedControls(TouchPending)));
			Hear(std::string(GamepadControlName(Modifier)) + "+" + std::string(GamepadControlName(Trigger)), 0);
			TouchPending = 0;
		}
		else if (bHearsChords)
		{
			TouchPending = Pressed;
		}
	}

	void FPlayerControls::ForgetTouches()
	{
		Touch.ReleaseAll();
		TouchPending = 0;
	}

	uint32 FPlayerControls::TouchedControls(uint16 Buttons) const
	{
		uint32 Controls = 0;
		for (uint32 Remaining = Buttons; Remaining != 0; Remaining &= Remaining - 1)
		{
			const auto Control = GamepadControlNamed(Touch.KeyOf(static_cast<EPadButton>(std::countr_zero(Remaining))));
			Controls |= Control ? GamepadControlBit(*Control) : 0;
		}
		return Controls;
	}

	bool FPlayerControls::TriggerChord(uint32 Held, EGamepadControl Trigger)
	{
		for (int32 Index = 0; Index < PortActionCount; ++Index)
		{
			const EControlAction Action = static_cast<EControlAction>(static_cast<int32>(EControlAction::SaveState) + Index);
			for (const std::string& Binding : Bindings.Keys(Action))
			{
				const std::optional<FControllerChord> Chord = ControllerChordOf(Binding);
				const std::optional<EGamepadControl> Modifier = Chord ? GamepadControlNamed(Chord->Modifier) : std::nullopt;
				if (Modifier && Chord->Trigger == GamepadControlName(Trigger) && (Held & GamepadControlBit(*Modifier)) != 0)
				{
					ChordsPressed |= PortKeyBit(Action);
					return true;
				}
			}
		}
		return false;
	}

	void FPlayerControls::HearSticks(FGamepad& Gamepad)
	{
		const std::array<float, 4> Sticks = SticksOf(Gamepad.Reading);
		for (std::size_t Axis = 0; Axis < Sticks.size(); ++Axis)
		{
			// Heard once as it passes half way, again only once it has come back near the middle.
			if (std::abs(Sticks[Axis]) < StickBack)
			{
				Gamepad.Pushed[Axis] = false;
			}
			else if (std::abs(Sticks[Axis]) >= StickPushed && !Gamepad.Pushed[Axis])
			{
				Gamepad.Pushed[Axis] = true;
				Hear(StickAxes[Axis], Sticks[Axis] > 0.0f ? 1 : -1);
			}
		}
	}

	void FPlayerControls::Use(const FGamepad* Gamepad)
	{
		const EButtonIconSet Before = ShownIcons();
		// Anything pressed, on whatever device, is the player's controller.
		bHasController = true;
		bUsingGamepad = Gamepad != nullptr;
		if (bUsingTouch)
		{
			bUsingTouch = false;
			ForgetTouches();
		}
		if (Gamepad != nullptr)
		{
			LastGamepad = Gamepad->Id;
			LastGamepadIcons = Gamepad->Icons;
		}
		IconsMayChange(Before);
	}

	void FPlayerControls::IconsMayChange(EButtonIconSet Before)
	{
		Changes += ShownIcons() != Before ? 1 : 0;
	}

	void FPlayerControls::Hear(std::string_view Key, int32 Axis)
	{
		if (bListening)
		{
			Heard.push_back({std::string(Key), Axis});
		}
	}

	FPlayedFrame FPlayerControls::TakeFrame(float DeltaSeconds, bool bCameraShoulders, bool bSecondPort)
	{
		if (bSecondPort != bSecondRead)
		{
			bSecondRead = bSecondPort;
			First = bSecondPort && bUsingGamepad ? LastGamepad : 0;
			Second = 0;
		}
		FPlayedFrame Frame;
		Frame.View = TakeView(DeltaSeconds, bCameraShoulders);
		Frame.PortKeys = TakePortKeys();
		// A gamepad in use is a DualShock in analog mode to the game, as the touch pad's stick is; the keyboard is a digital pad.
		const bool bGamepad = bUsingGamepad && LastGamepad != 0;
		Frame.Pads.bConnected = bHasController;
		Frame.Pads.bMotor = bGamepad;
		if (Second != 0)
		{
			Frame.Pads.bSecondConnected = true;
			Frame.Pads.SecondHeld = HeldPad(true);
			Frame.Pads.SecondHeld.bAnalog = true;
		}
		if (!bListening)
		{
			Frame.Held = HeldPad(false);
			Frame.Held.bAnalog = bGamepad;
			if (bUsingTouch)
			{
				Frame.Held = WithTouch(Frame.Held, Touch.Take(Bindings));
			}
		}

		for (FKeyState& Key : Keys)
		{
			Key.bFresh = false;
		}
		std::erase_if(Keys, [](const FKeyState& Key) { return !Key.bDown; });
		for (FGamepad& Gamepad : Gamepads)
		{
			Gamepad.Fresh = 0;
		}
		MouseRight = 0.0f;
		MouseAway = 0.0f;
		WheelForward = 0.0f;
		return Frame;
	}

	std::array<FPlayerControls::FGamepadId, 2> FPlayerControls::MotorGamepads() const
	{
		return {LastGamepad != Second ? LastGamepad : 0, Second};
	}

	FFieldViewInput FPlayerControls::TakeView(float DeltaSeconds, bool bCameraShoulders)
	{
		const float MouseDegrees = MouseDegreesPerCount(Bindings.MouseSensitivity);
		const float StickSeconds = StickRateScale(Bindings.StickSensitivity) * DeltaSeconds;
		FFieldViewInput View;
		View.Turn = Push(EControlAction::ViewTurn) * FFieldViewInput::TurnPerSecond * StickSeconds + Move(EControlAction::ViewTurn) * MouseDegrees;
		View.Tilt = Push(EControlAction::ViewTilt) * FFieldViewInput::TiltPerSecond * StickSeconds + Move(EControlAction::ViewTilt) * MouseDegrees;
		View.Wheel = Move(EControlAction::ViewZoom);
		View.Zoom = Push(EControlAction::ViewZoom) * FFieldViewInput::ZoomPerSecond * DeltaSeconds + View.Wheel * ZoomPerWheelNotch;
		if (bCameraShoulders && Bindings.CameraButtons == ECameraButtons::Zoom)
		{
			const int32 Nearer = (IsHeld(EControlAction::R1) ? 1 : 0) - (IsHeld(EControlAction::L1) ? 1 : 0);
			View.Zoom += static_cast<float>(Nearer) * FFieldViewInput::ZoomPerSecond * DeltaSeconds;
		}
		const bool bReset = IsHeld(EControlAction::ViewReset);
		View.bReset = bReset && !bResetHeld;
		bResetHeld = bReset;
		return View;
	}

	std::vector<EControlAction> FPlayerControls::TakePortKeys()
	{
		uint32 Held = 0;
		for (const FBoundKey& Key : Bound)
		{
			Held |= IsPortAction(Key.Action) && IsHeld(Key, false) ? PortKeyBit(Key.Action) : 0;
		}
		const uint32 Pressed = (Held & ~PortKeysHeld) | ChordsPressed;
		PortKeysHeld = Held;
		ChordsPressed = 0;
		std::vector<EControlAction> Actions;
		for (int32 Index = 0; Index < PortActionCount && !bListening; ++Index)
		{
			const EControlAction Action = static_cast<EControlAction>(static_cast<int32>(EControlAction::SaveState) + Index);
			if ((Pressed & PortKeyBit(Action)) != 0)
			{
				Actions.push_back(Action);
			}
		}
		return Actions;
	}

	FPadState FPlayerControls::HeldPad(bool bSecond) const
	{
		FPadState Pad;
		uint16 ByStick = 0;
		uint16 ByOther = 0;
		for (const FBoundKey& Key : Bound)
		{
			const std::optional<EPadButton> Button = PadButtonOf(Key.Action);
			if (Button && IsHeld(Key, bSecond))
			{
				(Key.Stick != 0 ? ByStick : ByOther) |= FPadState::Bit(*Button);
			}
		}
		Pad.Buttons = static_cast<uint16>(ByStick | ByOther);
		Pad.StickButtons = static_cast<uint16>(ByStick & ~ByOther & Directions);
		if (!bSecond && Bindings.CameraButtons == ECameraButtons::Zoom)
		{
			Pad.ZoomButtons = Pad.Buttons & (FPadState::Bit(EPadButton::L1) | FPadState::Bit(EPadButton::R1));
		}
		// The second controller is an analog pad, whose left stick the game reads where the directions are on none.
		const int32 Stick = bSecond ? std::max(DirectionStick, 1) : DirectionStick;
		if (Stick == 0)
		{
			return Pad;
		}
		float X = 0.0f;
		float Y = 0.0f;
		for (const FGamepad& Gamepad : Gamepads)
		{
			const float GamepadX = Stick == 2 ? Gamepad.Reading.RightX : Gamepad.Reading.LeftX;
			const float GamepadY = Stick == 2 ? Gamepad.Reading.RightY : Gamepad.Reading.LeftY;
			if ((Gamepad.Id == Second) == bSecond && GamepadX * GamepadX + GamepadY * GamepadY > std::max(X * X + Y * Y, StickDeadZone * StickDeadZone))
			{
				X = GamepadX;
				Y = GamepadY;
			}
		}
		Pad.StickX = ReportByte(X);
		// The report's vertical axis grows downward.
		Pad.StickY = ReportByte(-Y);
		return Pad;
	}

	bool FPlayerControls::IsHeld(const FBoundKey& Key, bool bSecond) const
	{
		if (Key.Control)
		{
			const uint32 Bit = GamepadControlBit(*Key.Control);
			return std::any_of(Gamepads.begin(), Gamepads.end(),
				[&](const FGamepad& Gamepad) { return (Gamepad.Id == Second) == bSecond && (Gamepad.Held() & Bit) != 0; });
		}
		return !bSecond && std::any_of(Keys.begin(), Keys.end(), [&Key](const FKeyState& State) { return State.Key == Key.Key && !State.bSpent; });
	}

	bool FPlayerControls::IsHeld(EControlAction Action) const
	{
		return std::any_of(Bound.begin(), Bound.end(), [this, Action](const FBoundKey& Key) { return Key.Action == Action && IsHeld(Key, false); });
	}

	float FPlayerControls::Push(EControlAction Action) const
	{
		float Greatest = 0.0f;
		const auto Take = [&Greatest](const FBoundKey& Key, float Value)
		{
			if (std::abs(Value) > std::abs(Greatest))
			{
				Greatest = Key.bNegated ? -Value : Value;
			}
		};
		for (const FBoundKey& Key : Bound)
		{
			if (Key.Action != Action)
			{
				continue;
			}
			Take(Key, IsHeld(Key, false) ? 1.0f : 0.0f);
			const auto Axis = std::find(StickAxes.begin(), StickAxes.end(), Key.Key);
			for (const FGamepad& Gamepad : Gamepads)
			{
				if (Axis != StickAxes.end() && Gamepad.Id != Second)
				{
					const float Value = SticksOf(Gamepad.Reading)[static_cast<std::size_t>(Axis - StickAxes.begin())];
					Take(Key, PastDeadZone(Value) * static_cast<float>(AxisWay(Key.Key)));
				}
			}
		}
		return Greatest;
	}

	float FPlayerControls::Move(EControlAction Action) const
	{
		float Greatest = 0.0f;
		for (const FBoundKey& Key : Bound)
		{
			const float Value = Key.Action != Action ? 0.0f : Key.Key == MouseX ? MouseRight : Key.Key == MouseY ? MouseAway : Key.Key == MouseWheel ? WheelForward : 0.0f;
			if (std::abs(Value) > std::abs(Greatest))
			{
				Greatest = Key.bNegated ? -Value : Value;
			}
		}
		return Greatest;
	}

	void FPlayerControls::Listen(bool bInListening, bool bControllerChords)
	{
		if (bListening && !bInListening)
		{
			// What was pressed for the page is not the game's too.
			for (FKeyState& Key : Keys)
			{
				Key.bSpent = true;
			}
			for (FGamepad& Gamepad : Gamepads)
			{
				Gamepad.Spent |= Gamepad.Down;
				Gamepad.Fresh = 0;
			}
			Touch.TakeButtons();
			Touch.SuppressButtons(Touch.HeldButtons());
		}
		bListening = bInListening;
		bHearsChords = bInListening && bControllerChords;
		Heard.clear();
		Pending.reset();
		TouchPending = 0;
		ChordsPressed = 0;
		TravelRight = 0.0f;
		TravelAway = 0.0f;
		for (FGamepad& Gamepad : Gamepads)
		{
			Gamepad.Pushed = {};
		}
	}

	std::optional<FPressedKey> FPlayerControls::TakePressed()
	{
		if (Heard.empty())
		{
			return std::nullopt;
		}
		FPressedKey Next = std::move(Heard.front());
		Heard.pop_front();
		return Next;
	}

	EInputFamily FPlayerControls::LastFamily() const
	{
		return FamilyOfIconSet(ShownIcons());
	}

	FButtonGlyph FPlayerControls::Glyph(EPadButton Button) const
	{
		return ButtonGlyph(Button, Bindings, ShownIcons());
	}

	EButtonIconSet FPlayerControls::ShownIcons() const
	{
		if (bUsingTouch)
		{
			return EButtonIconSet::PlayStation;
		}
		return bUsingGamepad ? ControllerIconSet(Bindings.ControllerIcons, LastGamepadIcons) : EButtonIconSet::Keyboard;
	}

	FPlayerControls::FGamepad* FPlayerControls::Find(FGamepadId Id)
	{
		const auto At = std::find_if(Gamepads.begin(), Gamepads.end(), [Id](const FGamepad& Gamepad) { return Gamepad.Id == Id; });
		return At != Gamepads.end() ? &*At : nullptr;
	}
}
