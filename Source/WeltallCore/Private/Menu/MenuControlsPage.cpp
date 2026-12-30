#include "Menu/MenuControlsPage.h"

#include "Menu/MenuButtonIcons.h"
#include "Menu/MenuProgram.h"
#include "Menu/OptionsText.h"
#include "Menu/SettingsRows.h"

#include <algorithm>
#include <optional>

namespace Weltall
{
	namespace
	{
		namespace Text = OptionsText::Controls;

		enum class ERowKind : uint8
		{
			Device,
			Heading,
			Action,
			AlwaysRun,
			AnalogMovement,
			WalkIntoDoors,
			StopAtDoors,
			OriginalButtonIcons,
			ControllerIcons,
			ButtonLayout,
			CameraButtons,
			MouseSensitivity,
			StickSensitivity,
			TouchMovement,
			TouchOpacity,
			TouchVibration,
			Reset,
		};

		/** A row: its kind, its label, its words (a button's label is what it does first, its help all it does on the US discs), and its action. */
		struct FControlsRow
		{
			ERowKind Kind = ERowKind::Action;
			OptionsText::FWords Label = "";
			const OptionsText::FRow* Words = nullptr;
			EControlAction Action = EControlAction::Up;
		};

		constexpr FControlsRow KeysOf(const OptionsText::FRow& Words, EControlAction Action)
		{
			return {ERowKind::Action, Words.Label, &Words, Action};
		}

		constexpr FControlsRow Setting(ERowKind Kind, const OptionsText::FRow& Words)
		{
			return {Kind, Words.Label, &Words};
		}

		constexpr std::array<FControlsRow, 45> PageRows{{
			{ERowKind::Device, Text::Device},
			{ERowKind::Heading, Text::ButtonsHeading},
			KeysOf(Text::Up, EControlAction::Up),
			KeysOf(Text::Down, EControlAction::Down),
			KeysOf(Text::Left, EControlAction::Left),
			KeysOf(Text::Right, EControlAction::Right),
			KeysOf(Text::Confirm, EControlAction::Cross),
			KeysOf(Text::Cancel, EControlAction::Circle),
			KeysOf(Text::Menu, EControlAction::Square),
			KeysOf(Text::Jump, EControlAction::Triangle),
			KeysOf(Text::CameraLeft, EControlAction::L1),
			KeysOf(Text::CameraRight, EControlAction::R1),
			KeysOf(Text::GearLeft, EControlAction::L2),
			KeysOf(Text::GearRight, EControlAction::R2),
			KeysOf(Text::Pause, EControlAction::Start),
			KeysOf(Text::Map, EControlAction::Select),
			KeysOf(Text::MessageLog, EControlAction::MessageLog),
			KeysOf(Text::DeathblowList, EControlAction::DeathblowList),
			KeysOf(Text::SpeedUp, EControlAction::SpeedUp),
			KeysOf(Text::SlowDown, EControlAction::SlowDown),
			Setting(ERowKind::AlwaysRun, Text::AlwaysRun),
			Setting(ERowKind::AnalogMovement, Text::AnalogMovement),
			Setting(ERowKind::WalkIntoDoors, Text::WalkIntoDoors),
			Setting(ERowKind::StopAtDoors, Text::StopAtDoors),
			Setting(ERowKind::OriginalButtonIcons, Text::OriginalButtonIcons),
			Setting(ERowKind::ControllerIcons, Text::ControllerIcons),
			Setting(ERowKind::ButtonLayout, Text::ButtonLayout),
			{ERowKind::Heading, Text::CameraHeading},
			KeysOf(Text::Rotate, EControlAction::ViewTurn),
			KeysOf(Text::Tilt, EControlAction::ViewTilt),
			KeysOf(Text::Zoom, EControlAction::ViewZoom),
			KeysOf(Text::ResetCamera, EControlAction::ViewReset),
			Setting(ERowKind::CameraButtons, Text::CameraButtons),
			Setting(ERowKind::MouseSensitivity, Text::MouseSensitivity),
			Setting(ERowKind::StickSensitivity, Text::StickSensitivity),
			{ERowKind::Heading, Text::StatesHeading},
			KeysOf(Text::SaveState, EControlAction::SaveState),
			KeysOf(Text::LoadState, EControlAction::LoadState),
			KeysOf(Text::NextSlot, EControlAction::NextStateSlot),
			KeysOf(Text::PreviousSlot, EControlAction::PreviousStateSlot),
			{ERowKind::Heading, Text::TouchHeading},
			Setting(ERowKind::TouchMovement, Text::TouchMovement),
			Setting(ERowKind::TouchOpacity, Text::TouchOpacity),
			Setting(ERowKind::TouchVibration, Text::TouchVibration),
			{ERowKind::Reset},
		}};

		/** The key that stops listening, which is therefore never bound by it. */
		constexpr std::string_view StopKey = "Escape";

		/** The menus' logical Square, which clears a key, and Triangle, which swaps a row's two. */
		constexpr uint16 ClearRole = 0x80;
		constexpr uint16 SwapRole = 0x10;
		/** The field's logical Cross, which runs, and Circle, which talks and opens a door. */
		constexpr uint16 RunRole = 0x40;
		constexpr uint16 ConfirmRole = 0x20;

		/** The axes a camera action can take. */
		constexpr std::array<std::string_view, 7> ViewAxes{
			"MouseX", "MouseY", "MouseWheelAxis", "Gamepad_LeftX", "Gamepad_LeftY", "Gamepad_RightX", "Gamepad_RightY"};

		bool IsViewAxisKey(std::string_view Key)
		{
			return std::find(ViewAxes.begin(), ViewAxes.end(), BoundKeyName(Key)) != ViewAxes.end();
		}

		/**
		 * How the page asks for a camera axis: the way the action takes the movement asked for (the mouse moved right
		 * turns the camera as its default does; moved up, it looks up as the default tilt's minus does; the wheel
		 * turned up and a stick pushed up come nearer), and the words asking for it on each device. The way is by the
		 * axis's own values, which the right stick has the other way up (AxisWay).
		 */
		struct FAxisAsked
		{
			EControlAction Action = EControlAction::ViewTurn;
			int32 Way = 1;
			OptionsText::FWords Mouse;
			OptionsText::FWords Stick;
		};

		constexpr std::array<FAxisAsked, 3> AxesAsked{{
			{EControlAction::ViewTurn, 1, Text::MoveMouseRight, Text::PushStickRight},
			{EControlAction::ViewTilt, -1, Text::MoveMouseUp, Text::PushStickUp},
			{EControlAction::ViewZoom, 1, Text::TurnWheelUp, Text::PushStickUp},
		}};

		const FAxisAsked& AxisAsked(EControlAction Action)
		{
			for (const FAxisAsked& Asked : AxesAsked)
			{
				if (Asked.Action == Action)
				{
					return Asked;
				}
			}
			return AxesAsked.front();
		}

		bool IsButton(EControlAction Action)
		{
			return PadButtonOf(Action).has_value();
		}

		const FControlsRow* RowAt(int32 Row)
		{
			return Row >= 0 && Row < static_cast<int32>(PageRows.size()) ? &PageRows[static_cast<std::size_t>(Row)] : nullptr;
		}

		const FControlsRow* ActionRow(int32 Row)
		{
			const FControlsRow* At = RowAt(Row);
			return At != nullptr && At->Kind == ERowKind::Action ? At : nullptr;
		}

		std::string_view LabelOf(EControlAction Action)
		{
			for (const FControlsRow& Row : PageRows)
			{
				if (Row.Kind == ERowKind::Action && Row.Action == Action)
				{
					return Row.Label;
				}
			}
			return {};
		}

		/** The Button layout row's values, in its words' order. */
		constexpr std::array<EButtonLayout, Text::ButtonLayoutValues.size()> Layouts{EButtonLayout::Usa, EButtonLayout::CircleConfirms, EButtonLayout::Japan};

		std::size_t LayoutValue(EButtonLayout Layout)
		{
			return static_cast<std::size_t>(std::find(Layouts.begin(), Layouts.end(), Layout) - Layouts.begin());
		}

		/** The level a sensitivity's row shows and steps; none for another row. */
		template <typename TBindings>
		auto* SensitivityOf(ERowKind Kind, TBindings& Bindings)
		{
			return Kind == ERowKind::MouseSensitivity ? &Bindings.MouseSensitivity : Kind == ERowKind::StickSensitivity ? &Bindings.StickSensitivity : nullptr;
		}

		/** The door pause's value: Off for none, else its seconds to a tenth. */
		std::string DoorPauseName(int32 Tenths)
		{
			if (Tenths == NoDoorPause)
			{
				return std::string(OptionsText::Off);
			}
			const std::string Seconds = std::to_string(Tenths / 10) + "." + std::to_string(Tenths % 10);
			return OptionsText::Fill(Text::DoorPauseSeconds, {Seconds});
		}
	}

	FMenuControlsPage::FMenuControlsPage(IMenuKeys& InKeys, bool bInJapaneseCommands)
		: Keys(InKeys), bJapaneseCommands(bInJapaneseCommands), Shown(InKeys.LastFamily()), PadIcons(InKeys.GamepadIcons())
	{
	}

	FMenuControlsPage::~FMenuControlsPage()
	{
		StopListening();
	}

	std::string_view FMenuControlsPage::Title()
	{
		return OptionsText::Titles::Controls;
	}

	std::vector<FSettingsRow> FMenuControlsPage::Rows(const FControlBindings& Bindings) const
	{
		std::vector<FSettingsRow> Rows;
		Rows.reserve(PageRows.size());
		const FControlBindings InGame = Bindings.LaidOutFor(bJapaneseCommands);
		const bool bKeyboard = Shown == EInputFamily::KeyboardAndMouse;
		for (int32 Row = 0; Row < static_cast<int32>(PageRows.size()); ++Row)
		{
			const FControlsRow& Kind = PageRows[static_cast<std::size_t>(Row)];
			FSettingsRow& Made = Rows.emplace_back();
			Made.Label = std::string(Kind.Label);
			switch (Kind.Kind)
			{
			case ERowKind::Device:
				Made.Value = std::string(bKeyboard ? Text::Keyboard : Text::Controller);
				Made.bReadOnly = true;
				break;
			case ERowKind::Heading:
				Made.bHeading = true;
				break;
			case ERowKind::Action:
				for (int32 Cell = 0; Cell < ControlSlots; ++Cell)
				{
					FButtonGlyph& Glyph = Made.Cells.emplace_back();
					Glyph.Set = IconSet(Shown, Bindings);
					Glyph.Key = std::string(InGame.KeyAt(Kind.Action, Shown, Cell));
					Glyph.Icon = Glyph.Key.empty() ? std::string() : ButtonIcon(Glyph.Set, Glyph.Key);
				}
				break;
			case ERowKind::AlwaysRun:
				Made.Value = std::string(Bindings.bAlwaysRun ? OptionsText::On : OptionsText::Off);
				break;
			case ERowKind::AnalogMovement:
				Made.Value = std::string(Bindings.bAnalogMovement ? OptionsText::On : OptionsText::Off);
				break;
			case ERowKind::WalkIntoDoors:
				Made.Value = std::string(Bindings.bWalkIntoDoors ? OptionsText::On : OptionsText::Off);
				break;
			case ERowKind::StopAtDoors:
				Made.Value = DoorPauseName(Bindings.DoorPause);
				break;
			case ERowKind::CameraButtons:
				Made.Value = SettingsRows::ChoiceName(Bindings.CameraButtons, Text::CameraButtonsValues);
				break;
			case ERowKind::OriginalButtonIcons:
				Made.Value = std::string(Bindings.bOriginalButtonIcons ? OptionsText::On : OptionsText::Off);
				break;
			case ERowKind::ButtonLayout:
				Made.Value = std::string(Text::ButtonLayoutValues[LayoutValue(InGame.ButtonLayout)]);
				break;
			case ERowKind::ControllerIcons:
				Made.Value = SettingsRows::ChoiceName(Bindings.ControllerIcons, Text::ControllerIconsValues);
				break;
			case ERowKind::MouseSensitivity:
			case ERowKind::StickSensitivity:
				Made.Value = std::to_string(*SensitivityOf(Kind.Kind, Bindings));
				break;
			case ERowKind::TouchMovement:
				Made.Value = SettingsRows::ChoiceName(Bindings.TouchMovement, Text::TouchMovementValues);
				break;
			case ERowKind::TouchOpacity:
				Made.Value = std::to_string(Bindings.TouchOpacity * 10) + "%";
				break;
			case ERowKind::TouchVibration:
				Made.Value = std::string(Bindings.bTouchVibration ? OptionsText::On : OptionsText::Off);
				break;
			case ERowKind::Reset:
				Made.Label = std::string(Text::ResetDevice[DeviceWords()]);
				break;
			}
			Made.Help = Help(Row);
		}
		return Rows;
	}

	std::array<std::string, 3> FMenuControlsPage::Help(int32 Row) const
	{
		const bool bKeyboard = Shown == EInputFamily::KeyboardAndMouse;
		std::array<std::string, 3> Lines;
		const FControlsRow* At = RowAt(Row);
		if (At == nullptr)
		{
			return Lines;
		}
		if (bListening && Row == ListenRow)
		{
			const std::string Asked = IsViewAxis(At->Action) ? std::string(bKeyboard ? AxisAsked(At->Action).Mouse : AxisAsked(At->Action).Stick)
															 : std::string(Text::PressKey[DeviceWords()]);
			if (IsPortAction(At->Action))
			{
				return {std::string(Text::PressShortcut), std::string(Text::PressChord), std::string(Text::StopListening)};
			}
			return {Asked, std::string(Text::StopListening), ""};
		}
		// The parts the help names, by their rows' names, which are the same in every game.
		const auto NameOf = [](uint16 Role)
		{
			const std::optional<EControlAction> Action = ActionOf(MenuRoleButton(Role, false));
			return Action ? LabelOf(*Action) : std::string_view();
		};
		switch (At->Kind)
		{
		case ERowKind::Device:
		case ERowKind::Heading:
			break;
		case ERowKind::Action:
			Lines = OptionsText::Fill(At->Words->Help);
			Lines[1] = OptionsText::Fill(Text::ClearAndSwap, {NameOf(ClearRole), NameOf(SwapRole)});
			break;
		case ERowKind::AlwaysRun:
			Lines = OptionsText::Fill(At->Words->Help, {NameOf(RunRole)});
			break;
		case ERowKind::WalkIntoDoors:
			Lines = OptionsText::Fill(At->Words->Help, {NameOf(ConfirmRole)});
			break;
		case ERowKind::AnalogMovement:
		case ERowKind::StopAtDoors:
		case ERowKind::CameraButtons:
		case ERowKind::OriginalButtonIcons:
		case ERowKind::ButtonLayout:
		case ERowKind::ControllerIcons:
		case ERowKind::MouseSensitivity:
		case ERowKind::StickSensitivity:
		case ERowKind::TouchMovement:
		case ERowKind::TouchOpacity:
		case ERowKind::TouchVibration:
			Lines = OptionsText::Fill(At->Words->Help);
			break;
		case ERowKind::Reset:
			Lines = OptionsText::Fill(Text::ResetHelp[DeviceWords()]);
			break;
		}
		if (Row == ToldRow)
		{
			Lines[2] = Told;
		}
		return Lines;
	}

	bool FMenuControlsPage::Follow()
	{
		const EInputFamily Family = Keys.LastFamily();
		const EButtonIconSet Icons = Keys.GamepadIcons();
		if (bListening || (Family == Shown && Icons == PadIcons))
		{
			return false;
		}
		Shown = Family;
		PadIcons = Icons;
		return true;
	}

	bool FMenuControlsPage::Step(int32 Row, int32 Direction, FControlBindings& Bindings)
	{
		const FControlsRow* At = RowAt(Row);
		if (At == nullptr || bListening)
		{
			return false;
		}
		switch (At->Kind)
		{
		case ERowKind::AlwaysRun:
			Bindings.bAlwaysRun = !Bindings.bAlwaysRun;
			return true;
		case ERowKind::AnalogMovement:
			Bindings.bAnalogMovement = !Bindings.bAnalogMovement;
			return true;
		case ERowKind::WalkIntoDoors:
			Bindings.bWalkIntoDoors = !Bindings.bWalkIntoDoors;
			return true;
		case ERowKind::StopAtDoors:
		{
			const int32 Next = std::clamp(Bindings.DoorPause + Direction, NoDoorPause, LongestDoorPause);
			if (Next == Bindings.DoorPause)
			{
				return false;
			}
			Bindings.DoorPause = Next;
			return true;
		}
		case ERowKind::CameraButtons:
			SettingsRows::StepChoice(Bindings.CameraButtons, Direction, static_cast<int32>(Text::CameraButtonsValues.size()));
			return true;
		case ERowKind::OriginalButtonIcons:
			Bindings.bOriginalButtonIcons = !Bindings.bOriginalButtonIcons;
			return true;
		case ERowKind::ButtonLayout:
			StepLayout(Row, Direction, Bindings);
			return true;
		case ERowKind::ControllerIcons:
			SettingsRows::StepChoice(Bindings.ControllerIcons, Direction, static_cast<int32>(Text::ControllerIconsValues.size()));
			return true;
		case ERowKind::MouseSensitivity:
		case ERowKind::StickSensitivity:
		{
			int32& Level = *SensitivityOf(At->Kind, Bindings);
			const int32 Next = std::clamp(Level + Direction, LowestSensitivity, HighestSensitivity);
			if (Next == Level)
			{
				return false;
			}
			Level = Next;
			return true;
		}
		case ERowKind::TouchMovement:
			Bindings.TouchMovement = Bindings.TouchMovement == ETouchMovement::Cross ? ETouchMovement::Stick : ETouchMovement::Cross;
			return true;
		case ERowKind::TouchOpacity:
		{
			const int32 Next = std::clamp(Bindings.TouchOpacity + Direction, LowestTouchOpacity, HighestTouchOpacity);
			if (Next == Bindings.TouchOpacity)
			{
				return false;
			}
			Bindings.TouchOpacity = Next;
			return true;
		}
		case ERowKind::TouchVibration:
			Bindings.bTouchVibration = !Bindings.bTouchVibration;
			return true;
		case ERowKind::Action:
		{
			const int32 Next = std::clamp(Slot + Direction, 0, ControlSlots - 1);
			if (Next == Slot)
			{
				return false;
			}
			Slot = Next;
			CursorMoved();
			return true;
		}
		case ERowKind::Device:
		case ERowKind::Heading:
		case ERowKind::Reset:
			break;
		}
		return false;
	}

	bool FMenuControlsPage::Activate(int32 Row, FControlBindings& Bindings)
	{
		const FControlsRow* At = RowAt(Row);
		if (At == nullptr || bListening)
		{
			return false;
		}
		switch (At->Kind)
		{
		case ERowKind::Device:
		case ERowKind::Heading:
		case ERowKind::MouseSensitivity:
		case ERowKind::StickSensitivity:
		case ERowKind::TouchOpacity:
			return false;
		case ERowKind::TouchMovement:
			Bindings.TouchMovement = Bindings.TouchMovement == ETouchMovement::Cross ? ETouchMovement::Stick : ETouchMovement::Cross;
			return true;
		case ERowKind::TouchVibration:
			Bindings.bTouchVibration = !Bindings.bTouchVibration;
			return true;
		case ERowKind::Action:
			bListening = true;
			ListenRow = Row;
			ListenedFrames = 0;
			ToldRow = -1;
			Keys.Listen(true, IsPortAction(At->Action));
			return true;
		case ERowKind::AlwaysRun:
			Bindings.bAlwaysRun = !Bindings.bAlwaysRun;
			return true;
		case ERowKind::AnalogMovement:
			Bindings.bAnalogMovement = !Bindings.bAnalogMovement;
			return true;
		case ERowKind::WalkIntoDoors:
			Bindings.bWalkIntoDoors = !Bindings.bWalkIntoDoors;
			return true;
		case ERowKind::StopAtDoors:
			// Confirm steps up, from the longest back round to none.
			Bindings.DoorPause = Bindings.DoorPause == LongestDoorPause ? NoDoorPause : Bindings.DoorPause + 1;
			return true;
		case ERowKind::CameraButtons:
			SettingsRows::StepChoice(Bindings.CameraButtons, 1, static_cast<int32>(Text::CameraButtonsValues.size()));
			return true;
		case ERowKind::OriginalButtonIcons:
			Bindings.bOriginalButtonIcons = !Bindings.bOriginalButtonIcons;
			return true;
		case ERowKind::ButtonLayout:
			StepLayout(Row, 1, Bindings);
			return true;
		case ERowKind::ControllerIcons:
			SettingsRows::StepChoice(Bindings.ControllerIcons, 1, static_cast<int32>(Text::ControllerIconsValues.size()));
			return true;
		case ERowKind::Reset:
			Bindings.ResetFamily(Shown);
			Tell(Row, std::string(Text::DeviceReset[DeviceWords()]));
			return true;
		}
		return false;
	}

	bool FMenuControlsPage::Clear(int32 Row, FControlBindings& Bindings)
	{
		const FControlsRow* At = ActionRow(Row);
		FControlBindings Changed = Editable(Bindings);
		if (At == nullptr || bListening || Changed.KeyAt(At->Action, Shown, Slot).empty())
		{
			return false;
		}
		if (IsButton(At->Action) && Changed.Count(At->Action, Shown) == 1)
		{
			Tell(Row, std::string(Text::CannotClear[DeviceWords()]));
			return false;
		}
		Changed.Clear(At->Action, Shown, Slot);
		Keep(std::move(Changed), Bindings);
		ToldRow = -1;
		return true;
	}

	EControlsHeard FMenuControlsPage::Heard(const FPressedKey& Pressed, FControlBindings& Bindings)
	{
		const FControlsRow* At = ActionRow(ListenRow);
		if (!bListening || At == nullptr)
		{
			return EControlsHeard::Ignored;
		}
		if (Pressed.Axis == 0 && Pressed.Key == StopKey)
		{
			StopListening();
			return EControlsHeard::Stopped;
		}
		const bool bAxisRow = IsViewAxis(At->Action);
		if (IsNegatedBinding(Pressed.Key) || !CanBindControl(At->Action, Pressed.Key)
			|| bAxisRow != (Pressed.Axis != 0) || (bAxisRow && !IsViewAxisKey(Pressed.Key)))
		{
			return EControlsHeard::Ignored;
		}
		// A key of either device goes among that device's keys, which the rows show from now.
		Shown = FamilyOfKey(Pressed.Key);
		// Whichever way the player moved is the one that does what the page asked for: a stick pulled down for the zoom
		// is then the way nearer, against the page's own.
		const FAxisAsked& Asked = AxisAsked(At->Action);
		const bool bInverted = bAxisRow && Pressed.Axis != 1;
		const std::string Binding = (bAxisRow && Pressed.Axis * AxisWay(Pressed.Key) != Asked.Way ? "-" : "") + Pressed.Key;
		const int32 Row = ListenRow;
		StopListening();
		FControlBindings Changed = Editable(Bindings);
		const std::optional<FBoundPlace> Was = Changed.Find(Binding);
		if (Was && Was->Action != At->Action && IsButton(Was->Action) && Changed.Count(Was->Action, Shown) == 1
			&& !CanBindControl(Was->Action, Changed.KeyAt(At->Action, Shown, Slot)))
		{
			Tell(Row, OptionsText::Fill(Text::OnlyKey, {LabelOf(Was->Action)}));
			return EControlsHeard::Refused;
		}
		if (bInverted)
		{
			Tell(Row, std::string(Text::Inverted));
		}
		Changed.Rebind(At->Action, Slot, Binding);
		Keep(std::move(Changed), Bindings);
		return EControlsHeard::Bound;
	}

	bool FMenuControlsPage::Swap(int32 Row, FControlBindings& Bindings)
	{
		const FControlsRow* At = ActionRow(Row);
		FControlBindings Changed = Editable(Bindings);
		if (At == nullptr || bListening || !Changed.SwapFirstTwo(At->Action, Shown))
		{
			return false;
		}
		Keep(std::move(Changed), Bindings);
		ToldRow = -1;
		return true;
	}

	bool FMenuControlsPage::Waited()
	{
		if (!bListening || ++ListenedFrames < ListenFrames)
		{
			return false;
		}
		StopListening();
		return true;
	}

	void FMenuControlsPage::CursorMoved()
	{
		ToldRow = -1;
		Told.clear();
	}

	EButtonIconSet FMenuControlsPage::IconSet(EInputFamily Family, const FControlBindings& Bindings) const
	{
		return Family == EInputFamily::KeyboardAndMouse ? EButtonIconSet::Keyboard : ControllerIconSet(Bindings.ControllerIcons, PadIcons);
	}

	void FMenuControlsPage::Tell(int32 Row, std::string Line)
	{
		ToldRow = Row;
		Told = std::move(Line);
	}

	FControlBindings FMenuControlsPage::Editable(const FControlBindings& Bindings) const
	{
		return Shown == EInputFamily::Gamepad ? Bindings.LaidOutFor(bJapaneseCommands) : Bindings;
	}

	void FMenuControlsPage::Keep(FControlBindings Changed, FControlBindings& Bindings) const
	{
		if (Bindings.ButtonLayout == EButtonLayout::Original && Changed.ButtonLayout != EButtonLayout::Original)
		{
			// While the face buttons are where the game's own layout has them, they go on following whichever game is played.
			FControlBindings Followed = Changed;
			if (Followed.ChangeButtonLayout(EButtonLayout::Original))
			{
				Changed = std::move(Followed);
			}
		}
		Bindings = std::move(Changed);
	}

	void FMenuControlsPage::StepLayout(int32 Row, int32 Direction, FControlBindings& Bindings)
	{
		Bindings = Bindings.LaidOutFor(bJapaneseCommands);
		std::size_t Value = LayoutValue(Bindings.ButtonLayout);
		SettingsRows::StepChoice(Value, Direction, static_cast<int32>(Layouts.size()));
		// Back at the game's own, the layout follows whichever game is played again.
		const EButtonLayout Own = bJapaneseCommands ? EButtonLayout::Japan : EButtonLayout::Usa;
		if (Bindings.ChangeButtonLayout(Layouts[Value] == Own ? EButtonLayout::Original : Layouts[Value]))
		{
			CursorMoved();
		}
		else
		{
			Tell(Row, std::string(Text::OwnButtonsKept));
		}
	}

	void FMenuControlsPage::StopListening()
	{
		if (bListening)
		{
			Keys.Listen(false);
		}
		bListening = false;
		ListenRow = -1;
	}
}
