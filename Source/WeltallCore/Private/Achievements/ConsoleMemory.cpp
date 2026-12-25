#include "Achievements/ConsoleMemory.h"

#include "Battle/BattleContext.h"
#include "Battle/BattleRuntime.h"
#include "Battle/Show/BattlePresentation.h"
#include "Battling/BattlingFight.h"
#include "Field/EventContext.h"
#include "Field/FieldRuntime.h"
#include "Game/BattleGameProgram.h"
#include "Game/BattlingGameProgram.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Game/GameSession.h"
#include "Sound/FieldMusic.h"
#include "Sound/GameSoundSession.h"
#include "Sound/GameSoundSystem.h"

#include <algorithm>

namespace Weltall
{
	namespace
	{
		namespace Kernel
		{
			constexpr uint32 FirstByte = 0x0;
			constexpr uint8 FirstByteValue = 3;
			constexpr uint32 Started = 0x922E;
			constexpr uint8 StartedMark = 0x55;
			constexpr uint32 FieldTrips = 0x4F30C;
			constexpr uint32 SongPlaying = 0x4F338;
			constexpr uint32 MapWord = 0x4F34C;
			/** Set as a read of the disc is broken off, which a battle's end does, until the next read. */
			constexpr uint32 DiscReadBroken = 0x4FE34;
			/** The high byte of the width the last drawing environment clears: set where the whole screen's 320 pixels are. */
			constexpr uint32 ClearWidthHigh = 0x56921;
			constexpr uint32 BattleShowCounts = 0x591AC;
			constexpr uint32 BattleMode = 0x591AD;
			constexpr uint32 VblankCount = 0x59488;
			constexpr uint32 PadQueue = 0x5A0FC;
			constexpr uint32 Party = 0x62590;
			constexpr uint32 SystemEffectRepeat = 0x67138;
			constexpr uint32 StateBlock = 0x6D634;
			constexpr uint32 PartyInGear = 0x6F8E5;
		}

		/** Above the kernel's own memory each program has its own. */
		constexpr uint32 ProgramMemory = 0x70000;

		namespace Field
		{
			constexpr uint32 PlayerControls = 0xADB68;
			constexpr uint32 OpenWindows = 0xB2174;
			constexpr uint32 WindowClosing = 0xC271C;
			constexpr uint32 WindowWidth = 0xC2748;
			constexpr uint32 WindowPortrait = 0xC2B2D;
			constexpr uint32 Movie = 0xC3A20;
			constexpr uint32 Variables = 0xC3E68;
			constexpr int32 FirstUnsavedVariable = FEventVariables::SavedCount;
		}

		/** The maps of the tower that is climbed by jumps, and where each keeps the leader's animation. */
		struct FLeaderAnimation
		{
			uint16 Map;
			uint32 Address;
		};
		constexpr FLeaderAnimation LeaderAnimations[] = {{49558, 0x137964}, {49559, 0x12A9E8}, {408, 0x10D2A4}, {49561, 0x1195A4}, {410, 0x10E064},
			{49563, 0x12DA00}, {49564, 0x126F54}, {417, 0x1151CC}, {49565, 0x12B738}, {49566, 0x129B74}, {49567, 0x12305C}, {49568, 0x127718},
			{49570, 0x1264CC}, {49571, 0x1294E0}};

		namespace Battle
		{
			constexpr uint32 Slots = 0xC3EB4;
			constexpr uint32 SlotSize = 0x1C;
			constexpr uint32 End = 0xC48EA;
			constexpr uint32 Combatants = 0xCCCE8;
			constexpr uint32 FirstDropKind = 0xCDCF4;
			constexpr uint32 FirstDrop = 0xCDCFC;
			constexpr uint32 Amounts = 0xD2C54;
			constexpr uint32 ApRecords = 0xD32A0;
			constexpr uint32 ApRecordSize = 8;
			constexpr uint32 TurnActor = 0xDE09F;
			constexpr uint32 ButtonCount = 0xDE0A2;
			constexpr uint32 CurrentAttack = 0xDE0A8;
			constexpr uint32 MenuState = 0xDE0A9;
			constexpr uint32 TurnOver = 0xDE0AA;
			constexpr uint32 GearHits = 0xDE0B3;
		}

		namespace Arena
		{
			constexpr uint32 BonusMenuCursor = 0x916AE;
			constexpr uint32 Round = 0x92950;
			constexpr uint32 HpGauge = 0x987EC;
			constexpr uint32 RoundsWon = 0x9881E;
			constexpr uint32 Gear = 0x99035;
			constexpr uint32 Level = 0x99D98;
			constexpr uint32 WinsPerSet = 0x99D9F;
		}

		/** The effect player's track the second channel of a system effect plays on. */
		constexpr int32 SystemEffectTrack = 15;
		constexpr int32 NoSongPlaying = -1;
		/** A state's place from here up lies on the world map. */
		constexpr uint16 WorldMapPlaces = 0x400;
		constexpr uint16 PlaceNumber = 0x3FFF;
	}

	FConsoleMemory::FConsoleMemory() : Memory(Size)
	{
		// Every address there is an answer for is known from the start, whichever program runs first.
		StartConsole();
		WriteBattlers(FBattleContext());
		for (int32 Index = Field::FirstUnsavedVariable; Index < FEventVariables::Count; ++Index)
		{
			Write<uint16>(Field::Variables + 2 * static_cast<uint32>(Index - Field::FirstUnsavedVariable), 0);
		}
		for (const uint32 Address : {Field::PlayerControls, Field::WindowClosing, Field::WindowPortrait, Battle::TurnActor, Battle::ButtonCount, Battle::CurrentAttack,
				 Battle::MenuState, Battle::TurnOver, Battle::GearHits, Arena::HpGauge, Arena::Gear, Arena::Level, Arena::WinsPerSet})
		{
			Write<uint8>(Address, 0);
		}
		for (const uint32 Address : {Field::OpenWindows, Field::WindowWidth, Field::Movie, Arena::BonusMenuCursor, Arena::RoundsWon})
		{
			Write<uint16>(Address, 0);
		}
		Write<int32>(Arena::Round, 0);
		WriteLeaderAnimation(0, 0);
		std::fill(Memory.begin() + ProgramMemory, Memory.end(), uint8{0});
	}

	void FConsoleMemory::StartConsole()
	{
		std::fill(Memory.begin(), Memory.end(), uint8{0});
		ProgramRuns = 0;
		bInBattle = false;
		EndSeen = BattleEnd::Running;
		MapWord = 0;
		Song = NoSongPlaying;
		WindowClosing = 0;
		Vblanks = 0;
		WriteState(FGameState());
		WriteParty({FGameState::EmptySlot, FGameState::EmptySlot, FGameState::EmptySlot});
		Write<uint8>(Kernel::FirstByte, Kernel::FirstByteValue);
		Write<uint8>(Kernel::Started, 0);
		Write<int32>(Kernel::FieldTrips, 0);
		Write<int32>(Kernel::SongPlaying, NoSongPlaying);
		Write<int32>(Kernel::MapWord, 0);
		Write<uint8>(Kernel::DiscReadBroken, 0);
		Write<uint8>(Kernel::ClearWidthHigh, 0);
		Write<uint8>(Kernel::BattleShowCounts, 0);
		Write<uint8>(Kernel::BattleMode, 0);
		Write<uint32>(Kernel::VblankCount, 0);
		Write<uint16>(Kernel::PadQueue, 0);
		Write<uint8>(Kernel::SystemEffectRepeat, 0);
	}

	void FConsoleMemory::Follow(const FGameLoop& Loop, const FGameSession& Session)
	{
		const FGameState& Game = Session.Game();
		WriteState(Game);
		Write<uint8>(Kernel::DiscReadBroken, 0);
		if (Loop.Stage() == EGameLoopStage::Boot)
		{
			return;
		}
		Write<uint8>(Kernel::Started, Kernel::StartedMark);
		if (bInBattle && Loop.ProgramRuns() != ProgramRuns)
		{
			// As the battle's program gives way to the next, its memory still stands for a moment under the battle's end.
			bInBattle = false;
			Write<uint8>(Kernel::BattleMode, 0);
			Write<uint8>(Kernel::BattleShowCounts, 0);
			return;
		}
		if (Loop.ProgramRuns() != ProgramRuns)
		{
			ProgramRuns = Loop.ProgramRuns();
			WindowClosing = 0;
			EndSeen = BattleEnd::Running;
			std::fill(Memory.begin() + ProgramMemory, Memory.end(), uint8{0});
		}
		if ((Game.Place() & PlaceNumber) < WorldMapPlaces)
		{
			MapWord = Game.Place();
		}
		WriteParty(Game.Party());
		Write<int32>(Kernel::FieldTrips, Session.Kernel().FieldTrips);
		Write<uint8>(Kernel::ClearWidthHigh, Loop.Program() == EGameProgram::Field ? 0 : 1);
		Write<uint8>(Kernel::BattleMode, 0);
		Write<uint8>(Kernel::BattleShowCounts, 0);
		WriteSong(Session.Sound().FieldMusic().LoadedSong());
		Write<uint8>(Kernel::SystemEffectRepeat, Session.Sound().Sound()->Lock()->EffectRepeatsLeft(SystemEffectTrack));
		if (const FFieldProgram* FieldProgram = Loop.Field())
		{
			WriteField(*FieldProgram);
		}
		else if (const FBattleGameProgram* BattleProgram = Loop.Battle())
		{
			WriteBattle(*BattleProgram);
			WriteBattleParty(BattleProgram->Runtime().Context(), Game);
		}
		else if (const FBattlingGameProgram* BattlingProgram = Loop.Battling())
		{
			WriteBattling(*BattlingProgram);
		}
		Write<int32>(Kernel::MapWord, MapWord);
	}

	void FConsoleMemory::Vblank(FPadState Held)
	{
		Write<uint32>(Kernel::VblankCount, ++Vblanks);
		// The kernel keeps the pad's report with its two bytes changed over.
		Write<uint16>(Kernel::PadQueue, static_cast<uint16>(Held.Buttons << 8 | Held.Buttons >> 8));
	}

	uint32 FConsoleMemory::Read(uint32 Address, std::span<uint8> Bytes) const
	{
		uint32 Count = 0;
		for (; Count < Bytes.size() && Address < Size - Count && Known.test(Address + Count); ++Count)
		{
			Bytes[Count] = Memory[Address + Count];
		}
		return Count;
	}

	void FConsoleMemory::WriteState(const FGameState& Game)
	{
		uint32 Address = Kernel::StateBlock;
		for (const uint8 Byte : Game.Block())
		{
			Write<uint8>(Address++, Byte);
		}
	}

	void FConsoleMemory::WriteSong(int32 Playing)
	{
		// One song gives way to the next with none playing between, however fast the next is read.
		const bool bChanges = Playing != Song && Playing != NoSongPlaying && Song != NoSongPlaying;
		Song = bChanges ? NoSongPlaying : Playing;
		Write<int32>(Kernel::SongPlaying, Song);
	}

	void FConsoleMemory::WriteParty(const std::array<uint8, 3>& Characters)
	{
		for (uint32 Slot = 0; Slot < Characters.size(); ++Slot)
		{
			Write<uint32>(Kernel::Party + 4 * Slot, Characters[Slot]);
		}
	}

	void FConsoleMemory::WriteField(const FFieldProgram& Program)
	{
		const FEventContext& Context = Program.Runtime().Context();
		MapWord = Context.MapNumber;
		WriteParty(Context.PartyCharacters);
		Write<uint8>(Field::PlayerControls, Context.bPlayerControlled ? 1 : 0);
		Write<uint16>(Field::OpenWindows, Context.Messages.OpenMask);
		const FFieldMessageWindow& Window = Context.Messages.Windows[0];
		if (Window.Text)
		{
			WindowClosing = Window.Text->IsClosing() ? 1 : 0;
		}
		Write<uint8>(Field::WindowClosing, WindowClosing);
		Write<int16>(Field::WindowWidth, Window.Rect.Width);
		Write<uint8>(Field::WindowPortrait, Window.Portrait);
		Write<uint16>(Field::Movie, Context.Requests.Movie.Movie);
		for (int32 Index = Field::FirstUnsavedVariable; Index < FEventVariables::Count; ++Index)
		{
			Write<uint16>(Field::Variables + 2 * static_cast<uint32>(Index - Field::FirstUnsavedVariable), Context.Variables.Raw(2 * static_cast<uint32>(Index)));
		}
		const FEventActorState* Leader = Context.StateOf(Context.LeaderActor);
		WriteLeaderAnimation(MapWord, Leader != nullptr ? static_cast<uint8>(Leader->Animation) : uint8{0});
	}

	void FConsoleMemory::WriteLeaderAnimation(int32 Map, uint8 Animation)
	{
		for (const FLeaderAnimation& Kept : LeaderAnimations)
		{
			Write<uint8>(Kept.Address, Kept.Map == Map ? Animation : uint8{0});
		}
	}

	void FConsoleMemory::WriteBattle(const FBattleGameProgram& Program)
	{
		const FBattleContext& Context = Program.Runtime().Context();
		bInBattle = Program.Presentation().HasBegun();
		Write<uint8>(Kernel::BattleMode, bInBattle ? 1 : 0);
		Write<uint8>(Kernel::BattleShowCounts, Program.Presentation().Show.Sprites.bCountingTasks ? 1 : 0);
		Write<uint8>(Kernel::DiscReadBroken, Context.End != EndSeen && Context.End != BattleEnd::Running ? 1 : 0);
		EndSeen = Context.End;
		WriteBattlers(Context);
		Write<uint8>(Battle::TurnActor, Context.TurnActor);
		Write<uint8>(Battle::ButtonCount, Context.Party.ButtonCount);
		Write<uint8>(Battle::CurrentAttack, Context.CurrentAttack);
		Write<uint8>(Battle::MenuState, Context.Party.MenuState);
		Write<uint8>(Battle::TurnOver, Context.Party.bTurnOver ? 1 : 0);
		Write<uint8>(Battle::GearHits, Context.Party.GearHits);
	}

	void FConsoleMemory::WriteBattlers(const FBattleContext& Context)
	{
		for (uint32 Slot = 0; Slot < FBattleContext::SlotCount; ++Slot)
		{
			const FBattleSlot& Place = Context.Slots[Slot];
			const uint32 Record = Battle::Slots + Slot * Battle::SlotSize;
			Write<uint8>(Record + 0, Place.Group);
			Write<uint8>(Record + 1, Place.Place);
			Write<uint8>(Record + 2, Place.Occupant);
			Write<uint8>(Record + 3, Place.Presence);
			Write<uint8>(Record + 4, Place.InGear);
			Write<uint8>(Record + 5, Place.Byte5);
			Write<uint8>(Record + 6, Place.FacesLeft);

			const uint32 Combatant = Battle::Combatants + Slot * static_cast<uint32>(FBattleCombatant::RecordSize);
			VisitBattleCombatantLayout(Context.Combatants[Slot], [this, Combatant](std::size_t Offset, auto Value) { Write(Combatant + static_cast<uint32>(Offset), Value); });

			const FBattleApRecord& Ap = Context.ApRecords[Slot];
			const uint32 ApRecord = Battle::ApRecords + Slot * Battle::ApRecordSize;
			Write<uint8>(ApRecord + 0, Ap.StoredAp);
			Write<uint8>(ApRecord + 1, Ap.InGear);
		}
		for (uint32 Entry = 0; Entry < Context.Action.Amounts.size(); ++Entry)
		{
			Write<uint32>(Battle::Amounts + 4 * Entry, Context.Action.Amounts[Entry]);
		}
		for (uint32 Enemy = 0; Enemy < Context.Result.DropIds.size(); ++Enemy)
		{
			Write<uint8>(Battle::FirstDropKind + Enemy, Context.Result.DropKinds[Enemy]);
			Write<uint8>(Battle::FirstDrop + Enemy, Context.Result.DropIds[Enemy]);
		}
		Write<uint16>(Battle::End, Context.End);
	}

	void FConsoleMemory::WriteBattleParty(const FBattleContext& Context, const FGameState& Game)
	{
		const std::array<uint8, 3> Story = Game.Party();
		std::array<uint8, 3> Shown = Context.PartyCharacters;
		std::replace(Shown.begin(), Shown.end(), FBattleContext::NoCharacter, FGameState::EmptySlot);
		if (!Context.bPlayersOrder || !std::is_permutation(Shown.begin(), Shown.end(), Story.begin()))
		{
			return;
		}
		WriteParty(Shown);
		for (uint32 Slot = 0; Slot < Shown.size(); ++Slot)
		{
			const auto StorySlot = std::find(Story.begin(), Story.end(), Shown[Slot]) - Story.begin();
			Write<uint8>(Kernel::PartyInGear + Slot, Game.PartySlotInGear(static_cast<int32>(StorySlot)));
		}
	}

	void FConsoleMemory::WriteBattling(const FBattlingGameProgram& Program)
	{
		const FBattlingFight& Fight = Program.Fight();
		const FBattlingFighter& First = Fight.Fighters[0];
		Write<int16>(Arena::BonusMenuCursor, Fight.Menus.Cursors[static_cast<std::size_t>(EBattlingMenu::Bonus)]);
		Write<int32>(Arena::Round, Fight.Round);
		Write<uint8>(Arena::HpGauge, First.HpGauge);
		Write<int16>(Arena::RoundsWon, First.RoundsWon);
		Write<uint8>(Arena::Gear, First.Gear);
		Write<uint8>(Arena::Level, Fight.Settings.Level);
		Write<uint8>(Arena::WinsPerSet, Fight.Settings.WinsPerSet);
	}
}
