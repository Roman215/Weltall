#pragma once

#include "Field/FieldPlayerCamera.h"
#include "Foundation/Types.h"
#include "Input/ButtonGlyphs.h"
#include "Input/ControlBindings.h"
#include "Input/GamePads.h"
#include "Input/HidGamepads.h"
#include "Input/PadState.h"
#include "Input/TouchPad.h"
#include "Menu/MenuProgram.h"

#include <array>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Weltall
{
	/** What the player's controls do in a display frame. */
	struct FPlayedFrame
	{
		FFieldViewInput View;
		/** The port's own keys pressed since the frame before. */
		std::vector<EControlAction> PortKeys;
		FGamePads Pads;
		/** The first controller's buttons and stick. */
		FPadState Held;
	};

	/**
	 * The player's keyboard, mouse, gamepads and touch screen as the game has them, through the player's bindings: a host
	 * tells it what its devices do, by the names bindings give their keys, and takes a frame of the game's controls from it at
	 * each display frame. A key pressed and let go between two frames is held for one of them. The device last used picks the
	 * icons the buttons are shown with, and the touch pad is there while that is the touch screen. While the Controls page
	 * listens, the keys are heard for it to bind instead of played.
	 *
	 * Every gamepad is the first player's until the game reads its second port. From then on, a gamepad other than the one
	 * the first player was using is the second player's as soon as something is pressed on it, until the game stops reading
	 * the port or the gamepad is unplugged.
	 */
	class FPlayerControls final : public IMenuKeys, public IButtonGlyphs
	{
	public:
		/** A gamepad by its host's number for it, which is never 0. */
		using FGamepadId = uint32;

		WELTALLCORE_API explicit FPlayerControls(const FControlBindings& InBindings);

		/** The player changed the bindings: a key held through that does nothing new until it is let go. */
		WELTALLCORE_API void SetBindings(const FControlBindings& InBindings);

		/** A key of the keyboard or a button of the mouse went down or up. */
		WELTALLCORE_API void KeyChanged(std::string_view Key, bool bDown);
		/** The mouse moved, by its own counts: right and away from the player positive. */
		WELTALLCORE_API void MouseMoved(float Right, float Away);
		/** The mouse's wheel turned, by its notches: away from the player positive. */
		WELTALLCORE_API void WheelTurned(float Forward);
		/** The game's window lost the keyboard and mouse, whose keys are let go. */
		WELTALLCORE_API void LoseFocus();

		/** A gamepad was plugged in; Icons are its own symbols. */
		WELTALLCORE_API void GamepadAdded(FGamepadId Id, EButtonIconSet Icons);
		WELTALLCORE_API void GamepadRemoved(FGamepadId Id);
		/** Where a gamepad's controls stand now. */
		WELTALLCORE_API void GamepadMoved(FGamepadId Id, const FGamepadReading& Reading);

		/** The player has the touch screen in use: from a finger's touch on, or before any on a device that is one. */
		WELTALLCORE_API void UseTouch();
		/** The shape of the game's window, width over height, which the touch pad is laid out for. */
		WELTALLCORE_API void FollowWindow(float Aspect);
		/**
		 * A finger put down on the game's window, moved or lifted, X and Y in its width and height from the top left corner.
		 * Put down, whether the device is to vibrate for it: it landed on a control, and the player has that so.
		 */
		WELTALLCORE_API bool FingerDown(uint64 Finger, float X, float Y);
		WELTALLCORE_API void FingerMoved(uint64 Finger, float X, float Y);
		WELTALLCORE_API void FingerLifted(uint64 Finger);
		/** The touch pad, to be drawn over the game while the touch screen is in use; null otherwise. */
		const FTouchPad* ShownTouchPad() const { return bUsingTouch ? &Touch : nullptr; }

		/**
		 * The controls since the frame before, which DeltaSeconds passed since. bCameraShoulders: L1 and R1 may zoom the view, where
		 * the player has them so. bSecondPort: the game reads its second port now.
		 */
		WELTALLCORE_API FPlayedFrame TakeFrame(float DeltaSeconds, bool bCameraShoulders, bool bSecondPort);

		/** The gamepad each port's motor is on; 0 for none. */
		WELTALLCORE_API std::array<FGamepadId, 2> MotorGamepads() const;

		// IMenuKeys
		WELTALLCORE_API void Listen(bool bInListening, bool bControllerChords = false) override;
		WELTALLCORE_API std::optional<FPressedKey> TakePressed() override;
		WELTALLCORE_API EInputFamily LastFamily() const override;
		EButtonIconSet GamepadIcons() const override { return bUsingTouch ? EButtonIconSet::PlayStation : LastGamepadIcons; }

		// IButtonGlyphs
		WELTALLCORE_API FButtonGlyph Glyph(EPadButton Button) const override;
		uint32 Revision() const override { return Changes; }

	private:
		/** A key's state on the device it is on. */
		struct FKeyState
		{
			std::string Key;
			bool bDown = false;
			/** Pressed since the frame before. */
			bool bFresh = false;
			/** Held for nothing until it is let go. */
			bool bSpent = false;
		};

		struct FGamepad
		{
			FGamepadId Id = 0;
			EButtonIconSet Icons = EButtonIconSet::Xbox;
			FGamepadReading Reading;
			/** Its controls (EGamepadControl bits) as FKeyState has a key's. */
			uint32 Down = 0;
			uint32 Fresh = 0;
			uint32 Spent = 0;
			/** The axes of its sticks (LeftX, LeftY, RightX, RightY) heard pushed and not yet back. */
			std::array<bool, 4> Pushed{};

			uint32 Held() const { return (Down | Fresh) & ~Spent; }
		};

		/** A binding as it is read each frame. */
		struct FBoundKey
		{
			EControlAction Action = EControlAction::Up;
			std::string Key;
			/** The gamepad's control it is; none for the keyboard's and mouse's keys and every axis. */
			std::optional<EGamepadControl> Control;
			/** It belongs to a stick, as one of its directions or an axis: 1 the left, 2 the right, 0 none. */
			int32 Stick = 0;
			bool bNegated = false;
		};

		FGamepad* Find(FGamepadId Id);
		/** Whether a key is held on the devices of a port: the second's gamepad alone, or everything else. */
		bool IsHeld(const FBoundKey& Bound, bool bSecond) const;
		/** Whether any of an action's keys is held by the first player. */
		bool IsHeld(EControlAction Action) const;
		/** An action's push among the first player's keys and sticks, -1 to 1: the greatest of its keys'. */
		float Push(EControlAction Action) const;
		/** How far the mouse or its wheel moved an action. */
		float Move(EControlAction Action) const;
		FPadState HeldPad(bool bSecond) const;
		FFieldViewInput TakeView(float DeltaSeconds, bool bCameraShoulders);
		std::vector<EControlAction> TakePortKeys();
		/** The gamepad's control just went down. */
		void ControlPressed(FGamepad& Gamepad, EGamepadControl Control);
		/** Whether Trigger ends a chord bound to one of the port's keys with one of the controls Held before it, which it then presses. */
		bool TriggerChord(uint32 Held, EGamepadControl Trigger);
		/** What the fingers hold on the touch pad changed from Before. */
		void TouchChanged(uint16 Before);
		/** The fingers' touches, and what was made of them, forgotten. */
		void ForgetTouches();
		/** The gamepad's controls at the places of the touch pad's Buttons. */
		uint32 TouchedControls(uint16 Buttons) const;
		/** The player used a gamepad, or the keyboard and mouse (null). */
		void Use(const FGamepad* Gamepad);
		/** The icons are shown anew where the device now in use has others than Before. */
		void IconsMayChange(EButtonIconSet Before);
		/** The gamepad's sticks, for the axes heard as they pass half way. */
		void HearSticks(FGamepad& Gamepad);
		void Hear(std::string_view Key, int32 Axis);
		EButtonIconSet ShownIcons() const;

		FControlBindings Bindings;
		std::vector<FBoundKey> Bound;
		/** The stick the directions are bound to: 1 the left, 2 the right, 0 none. */
		int32 DirectionStick = 0;

		std::vector<FKeyState> Keys;
		std::vector<FGamepad> Gamepads;
		FTouchPad Touch;
		float MouseRight = 0.0f;
		float MouseAway = 0.0f;
		float WheelForward = 0.0f;

		bool bSecondRead = false;
		/** The gamepad the first player was using as the second port began to be read; 0 when that was the keyboard. */
		FGamepadId First = 0;
		FGamepadId Second = 0;

		bool bHasController = true;
		bool bUsingGamepad = false;
		bool bUsingTouch = false;
		FGamepadId LastGamepad = 0;
		EButtonIconSet LastGamepadIcons = EButtonIconSet::Xbox;
		uint32 Changes = 0;

		bool bListening = false;
		bool bHearsChords = false;
		std::deque<FPressedKey> Heard;
		/** The first of a chord's two controls, waiting for the second or to be let go. */
		std::optional<std::pair<FGamepadId, EGamepadControl>> Pending;
		/** The same of the touch pad's buttons. */
		uint16 TouchPending = 0;
		float TravelRight = 0.0f;
		float TravelAway = 0.0f;

		/** The port's keys (from SaveState on, a bit each) held at the last frame, and the chords pressed since it. */
		uint32 PortKeysHeld = 0;
		uint32 ChordsPressed = 0;
		bool bResetHeld = false;
	};
}
