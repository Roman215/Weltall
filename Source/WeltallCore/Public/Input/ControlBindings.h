#pragma once

#include "Foundation/Types.h"
#include "Input/PadState.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/** What the player's keys and buttons do: press one of the PlayStation controller's buttons, move the field's view, or act on the port's own features. */
	enum class EControlAction : uint8
	{
		Up,
		Down,
		Left,
		Right,
		Cross,
		Circle,
		Square,
		Triangle,
		L1,
		R1,
		L2,
		R2,
		Start,
		Select,
		/** The player's field camera: axes whose keys push them one way, or with a leading '-' the other. */
		ViewTurn,
		ViewTilt,
		ViewZoom,
		/** The view back as the game frames it. */
		ViewReset,
		/** The game saved to the state slot chosen, loaded from it, and the next or the previous slot chosen (SaveStateSlots.h). */
		SaveState,
		LoadState,
		NextStateSlot,
		PreviousStateSlot,
		/** The message log opened over the game, or closed (MessageLogScreen.h). */
		MessageLog,
		/** The party's Deathblows opened over a battle, or closed (DeathblowListScreen.h). */
		DeathblowList,
		/** The game a step faster, or back toward its own pace (BattleSpeed.h). */
		SpeedUp,
		SlowDown,
	};

	inline constexpr int32 ControlActionCount = 26;
	/**
	 * The port's own keys, which the game's controller has no button for, from SaveState on: the save states', the message
	 * log's, the Deathblow list's and the speed's.
	 */
	inline constexpr int32 PortActionCount = 8;

	/** Whether an action is one of the port's own keys (PortActionCount), acted on once as it is pressed. */
	inline constexpr bool IsPortAction(EControlAction Action)
	{
		return Action >= EControlAction::SaveState && Action <= EControlAction::SlowDown;
	}

	/**
	 * Whether two actions may be on the same key, for they never answer at the same time: the view goes back to the game's
	 * framing on the field and the world map, the Deathblow list opens in a battle.
	 */
	inline constexpr bool CanShareKey(EControlAction First, EControlAction Second)
	{
		return (First == EControlAction::ViewReset && Second == EControlAction::DeathblowList)
			|| (First == EControlAction::DeathblowList && Second == EControlAction::ViewReset);
	}

	/**
	 * Which of a controller's face buttons confirm, cancel, open the menu and jump: as the game played has them; as the USA
	 * release has them; with confirm and cancel changed over (Circle confirms and is the fierce attack, Cross cancels); or as
	 * the Japanese release has them, whose kernel leaves the face buttons unswapped (also Square jumps and is the weak attack,
	 * Triangle opens the menu).
	 */
	enum class EButtonLayout : uint8
	{
		Original,
		CircleConfirms,
		Japan,
		Usa,
	};

	/** The controller's printed symbols, or the family reported by its driver. */
	enum class EControllerIcons : uint8
	{
		Automatic,
		Xbox,
		PlayStation,
		Nintendo,
		SteamDeck,
	};

	/** What Camera left and right (L1, R1) do where they turn the camera: turn it, or zoom the player's view (R1 nearer). */
	enum class ECameraButtons : uint8
	{
		Rotate,
		Zoom,
	};

	/** What moves the party on the touch screen's pad: its cross, or a stick that walks any way at its push (as a gamepad's left stick). */
	enum class ETouchMovement : uint8
	{
		Cross,
		Stick,
	};

	/** The touch screen's pad drawn from LowestTouchOpacity to HighestTouchOpacity tenths of its full strength. */
	inline constexpr int32 LowestTouchOpacity = 2;
	inline constexpr int32 HighestTouchOpacity = 10;

	/** The devices a key belongs to, which draw its glyph from their own icons. */
	enum class EInputFamily : uint8
	{
		KeyboardAndMouse,
		Gamepad,
	};

	/** How many keys of each family the options screen shows an action with, and rebinds. */
	inline constexpr int32 ControlSlots = 2;

	/** The levels the view's sensitivity to the mouse and to a stick is set to; a new player's is the middle one. */
	inline constexpr int32 LowestSensitivity = 1;
	inline constexpr int32 HighestSensitivity = 10;
	inline constexpr int32 DefaultSensitivity = 5;

	/** How long the field ignores the directions after a map change, in tenths of a second: none (the original's) to a second. */
	inline constexpr int32 NoDoorPause = 0;
	inline constexpr int32 LongestDoorPause = 10;
	inline constexpr int32 DefaultDoorPause = 5;

	/** How many degrees the mouse turns or tilts the view for each count it moves, at a sensitivity level. */
	WELTALLCORE_API float MouseDegreesPerCount(int32 Level);

	/** How far a stick is pushed before it moves the view; from there on it moves it by 0 to 1 each way. */
	inline constexpr float ViewStickDeadZone = 0.4f;

	/** How much faster than its standard rates a stick held all the way turns and tilts the view, at a sensitivity level. */
	WELTALLCORE_API float StickRateScale(int32 Level);

	/** The PlayStation button an action presses; none for the view's. */
	WELTALLCORE_API std::optional<EPadButton> PadButtonOf(EControlAction Action);

	/** Whether an action is one of the view's axes (turn, tilt, zoom), which a stick or the mouse moves. */
	WELTALLCORE_API bool IsViewAxis(EControlAction Action);

	/** The action that presses a PlayStation button; none for the stick buttons, which the game's controller lacks. */
	WELTALLCORE_API std::optional<EControlAction> ActionOf(EPadButton Button);

	/** The key a binding names (the engine's name), without the sign that picks an axis's other direction. */
	WELTALLCORE_API std::string_view BoundKeyName(std::string_view Binding);

	/** Whether a binding takes an axis's other direction ('-' before the key's name). */
	WELTALLCORE_API bool IsNegatedBinding(std::string_view Binding);

	/**
	 * Which way of an axis is positive in the values a binding takes: 1 up, right and the wheel turned up, -1 for the right
	 * stick's vertical axis alone, whose values the engine's viewport turns round.
	 */
	WELTALLCORE_API int32 AxisWay(std::string_view Binding);

	/** The devices a key (by the engine's name) belongs to: a gamepad's keys are named Gamepad_. */
	WELTALLCORE_API EInputFamily FamilyOfKey(std::string_view Binding);

	struct FControllerChord
	{
		std::string_view Modifier;
		std::string_view Trigger;
	};

	/** An ordered pair of distinct controller buttons, written as Modifier+Trigger. */
	WELTALLCORE_API std::optional<FControllerChord> ControllerChordOf(std::string_view Binding);

	/** Only the port's shortcuts may take a controller chord. */
	WELTALLCORE_API bool CanBindControl(EControlAction Action, std::string_view Binding);

	/** Where a key is bound: its action, and its place among that action's keys of its family. */
	struct FBoundPlace
	{
		EControlAction Action = EControlAction::Up;
		int32 Slot = 0;

		bool operator==(const FBoundPlace&) const = default;
	};

	/**
	 * The keys bound to each action, by the engine's names for them (with a leading '-', an axis's
	 * other direction). A key does one thing: binding it to an action takes it off any other (CanShareKey's apart).
	 *
	 * The player's own name the face buttons' actions by what they do on the USA release: Cross confirms, Circle cancels,
	 * Square opens the menu, Triangle jumps. A game whose kernel reads those buttons otherwise plays through ForGame's.
	 */
	class FControlBindings
	{
	public:
		/**
		 * The port's defaults: on a gamepad the PlayStation's buttons where they sit on its controller
		 * (the face buttons by position, the shoulders and triggers, the menu buttons for Start and
		 * Select, the D-pad and the left stick for the directions) and the right stick for the view; on
		 * the keyboard W A S D and the arrows, E and Enter to confirm, Q and Escape to cancel, F for the
		 * menu, Space to jump, Tab and R, 1 and 4, P and Backspace, with the mouse for the view. A layout
		 * other than the USA's moves the face buttons as it says; the keyboard's keys are the same in all.
		 */
		WELTALLCORE_API static FControlBindings Defaults(EButtonLayout Layout = EButtonLayout::Original);

		const std::vector<std::string>& Keys(EControlAction Action) const { return Bound[static_cast<std::size_t>(Action)]; }

		/** Every key bound to Action, replacing its keys; each is taken off any other action. */
		WELTALLCORE_API void SetKeys(EControlAction Action, const std::vector<std::string>& Keys);

		/**
		 * Binds a key to Action in place of the Slot-th of its family's keys there (after them when
		 * Slot is past the last), and takes it off any other action.
		 */
		WELTALLCORE_API void Bind(EControlAction Action, int32 Slot, std::string_view Binding);

		/**
		 * Binds a key to Action as the Slot-th of its family's keys there (after them when Slot is past the last).
		 * Where the key was another action's, that action takes the key it replaces in its place, or just loses it
		 * when the slot was free; where it was Action's own in another slot, the two change places.
		 */
		WELTALLCORE_API void Rebind(EControlAction Action, int32 Slot, std::string_view Binding);

		/** Takes a key off whatever actions it is bound to. */
		WELTALLCORE_API void Unbind(std::string_view Key);

		/** Takes the Slot-th key of a family off Action; nothing when it has fewer. */
		WELTALLCORE_API void Clear(EControlAction Action, EInputFamily Family, int32 Slot);

		/** Action's first two keys of a family change places (the first is the one its glyph shows); false when it has fewer than two. */
		WELTALLCORE_API bool SwapFirstTwo(EControlAction Action, EInputFamily Family);

		/** A family's keys put back as the layout's defaults have them, the other family's kept. */
		WELTALLCORE_API void ResetFamily(EInputFamily Family);

		/**
		 * Takes another layout: each pair of face buttons it changes over (confirm and cancel; menu and jump) moves to its
		 * places where both still have the old layout's gamepad keys and no others. Returns false when a pair the player
		 * bound otherwise kept its keys.
		 */
		WELTALLCORE_API bool ChangeButtonLayout(EButtonLayout Layout);

		/** The layout as a game has it, with the Japanese commands (FKernelPad::HasJapaneseCommands) or without: never Original. */
		WELTALLCORE_API EButtonLayout LayoutFor(bool bJapanese) const;

		/** These with the layout LayoutFor gives, their gamepad keys at its places: what the player has in that game. */
		WELTALLCORE_API FControlBindings LaidOutFor(bool bJapanese) const;

		/**
		 * The bindings a game plays through: LaidOutFor's, each face button's action standing for the button that game's
		 * kernel reads as it. With the Japanese commands, whose Circle confirms, the player's confirm keys press Circle.
		 */
		WELTALLCORE_API FControlBindings ForGame(bool bJapanese) const;

		/** The first key of a family bound to Action (the one its glyph shows), empty when there is none. */
		WELTALLCORE_API std::string_view FirstKey(EControlAction Action, EInputFamily Family) const;

		/** The Slot-th key of a family bound to Action, empty when it has fewer. */
		WELTALLCORE_API std::string_view KeyAt(EControlAction Action, EInputFamily Family, int32 Slot) const;

		/** Whether the speed has a key of its own, which leaves the camera's buttons to the camera outside a battle. */
		bool HasSpeedKeys() const { return !Keys(EControlAction::SpeedUp).empty() || !Keys(EControlAction::SlowDown).empty(); }

		/** How many keys of a family are bound to Action. */
		WELTALLCORE_API int32 Count(EControlAction Action, EInputFamily Family) const;

		/** Where a key (by its name, in either direction) is bound, the first of two actions sharing it; none when it is free. */
		WELTALLCORE_API std::optional<FBoundPlace> Find(std::string_view Key) const;

		/** The party runs on the field unless the run button is held, which then walks. Off: it runs while the button is held, as the original. */
		bool bAlwaysRun = true;
		/** The stick walks the party in any direction, slowly when pushed lightly. Off: the d-pad's eight directions, as the original. */
		bool bAnalogMovement = true;
		/** A door opens when the party walks into it, as it does for the confirm button pressed at it. Off: the button alone, as the original. */
		bool bWalkIntoDoors = true;
		/**
		 * After a map change the directions move nothing for this many tenths of a second, held or pressed; held on past it,
		 * they walk. NoDoorPause: they walk on at once, as the original's.
		 */
		int32 DoorPause = DefaultDoorPause;
		/** What the camera's buttons do on the field and the world map; the touch screen's always rotate. */
		ECameraButtons CameraButtons = ECameraButtons::Rotate;
		/** Keep the original PlayStation button pictures instead of showing the bound keys or controller buttons. */
		bool bOriginalButtonIcons = false;
		/** Override the gamepad driver's button symbols without moving any bindings. */
		EControllerIcons ControllerIcons = EControllerIcons::Automatic;
		/** The face buttons' layout, whose places the original pictures show (ChangeButtonLayout moves the keys). */
		EButtonLayout ButtonLayout = EButtonLayout::Original;
		/** Whether these are ForGame's for a game with the Japanese commands. Not one of the player's settings. */
		bool bForJapaneseCommands = false;
		/** How fast the mouse and a stick move the view: levels from LowestSensitivity to HighestSensitivity. */
		int32 MouseSensitivity = DefaultSensitivity;
		int32 StickSensitivity = DefaultSensitivity;
		/** The touch screen's pad: what moves the party, how strongly it is drawn (in tenths), and whether a press vibrates the device. */
		ETouchMovement TouchMovement = ETouchMovement::Cross;
		int32 TouchOpacity = HighestTouchOpacity;
		bool bTouchVibration = true;

		bool operator==(const FControlBindings&) const = default;

	private:
		/** The Slot-th key of a family bound to Action, null when it has fewer. */
		std::string* KeyIn(EControlAction Action, EInputFamily Family, int32 Slot);

		/** The action's own binding of a key, in either direction; null when it has none. */
		std::string* BindingOf(EControlAction Action, std::string_view Key);

		std::array<std::vector<std::string>, ControlActionCount> Bound;
	};
}
