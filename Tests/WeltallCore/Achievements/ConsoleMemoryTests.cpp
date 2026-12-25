#include "Achievements/ConsoleMemory.h"
#include "Battle/BattleRuntime.h"
#include "Field/FieldRuntime.h"
#include "Game/BattleGameProgram.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Game/GameSession.h"
#include "Game/GameState.h"
#include "Media/Iso9660.h"
#include "Sound/FieldMusic.h"
#include "Support/GameDiscs.h"
#include "Support/PlayedRun.h"
#include "Support/StorySweepStrength.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <vector>

using namespace Weltall;

// The original's memory as the achievements read it, written from the port's programs.

namespace
{
	constexpr uint32 FieldTrips = 0x4F30C;
	constexpr uint32 SongPlaying = 0x4F338;
	constexpr uint32 MapWord = 0x4F34C;
	constexpr uint32 BattleMode = 0x591AD;
	constexpr uint32 VblankCount = 0x59488;
	constexpr uint32 PadQueue = 0x5A0FC;
	constexpr uint32 Party = 0x62590;
	constexpr uint32 StateBlock = 0x6D634;
	constexpr uint32 PlayerControls = 0xADB68;
	constexpr uint32 UnsavedVariables = 0xC3E68;
	constexpr uint32 BattleResult = 0xC48EA;
	constexpr uint32 Combatants = 0xCCCE8;

	template <typename T>
	T Read(const FConsoleMemory& Memory, uint32 Address)
	{
		std::array<uint8, sizeof(T)> Bytes{};
		INFO("Address " << std::hex << Address);
		REQUIRE(Memory.Read(Address, Bytes) == sizeof(T));
		uint32 Value = 0;
		for (std::size_t Byte = 0; Byte < sizeof(T); ++Byte)
		{
			Value |= uint32{Bytes[Byte]} << (8 * Byte);
		}
		return static_cast<T>(Value);
	}

	/** The game played with its memory followed frame by frame, as the achievements' client has it done. */
	struct FFollowedRun : Testing::FPlayedRun
	{
		using FPlayedRun::FPlayedRun;

		void StartConsole() override { Memory.StartConsole(); }
		void Follow(bool bNewProgram) override
		{
			FPlayedRun::Follow(bNewProgram);
			Memory.Follow(*Run->Loop(), *Run->Session());
			Memory.Vblank({});
		}

		FConsoleMemory Memory;
	};
}

TEST_CASE("The console's memory answers for what it knows of and for nothing else", "[Achievements]")
{
	const FConsoleMemory Memory;
	std::array<uint8, 4> Bytes{};
	CHECK(Memory.Read(MapWord, Bytes) == 4);
	CHECK(Memory.Read(Combatants, Bytes) == 4);
	// Between the kernel's song and its map lies nothing the port has an answer for.
	CHECK(Memory.Read(SongPlaying + 4, Bytes) == 0);
	// The state block's last bytes, then none.
	CHECK(Memory.Read(StateBlock + static_cast<uint32>(FGameState::BlockSize) - 2, Bytes) == 2);
	// Past the console's memory, and on over its end.
	CHECK(Memory.Read(FConsoleMemory::Size, Bytes) == 0);
	CHECK(Memory.Read(0xFFFFFFFF, Bytes) == 0);
	CHECK(Memory.Read(FConsoleMemory::Size - 1, Bytes) == 0);
}

TEST_CASE("A vertical blank counts on and holds the pad's report as the kernel keeps it", "[Achievements]")
{
	FConsoleMemory Memory;
	Memory.Vblank({FPadState::Bit(EPadButton::Up)});
	CHECK(Read<uint32>(Memory, VblankCount) == 1);
	// The directions are the high half of the second byte.
	CHECK(Read<uint8>(Memory, PadQueue + 1) == 0x10);
	Memory.Vblank({FPadState::Bit(EPadButton::Cross)});
	CHECK(Read<uint32>(Memory, VblankCount) == 2);
	CHECK(Read<uint8>(Memory, PadQueue + 1) == 0);
	CHECK(Read<uint8>(Memory, PadQueue) == 0x40);
	Memory.StartConsole();
	CHECK(Read<uint32>(Memory, VblankCount) == 0);
	CHECK(Read<int32>(Memory, SongPlaying) == -1);
}

TEST_CASE("On the field the console's memory holds the map, the party, the song and the scripts' variables", "[Achievements][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	constexpr uint16 ForestMap = 15;
	FFollowedRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Play(300);
	const FEventContext& Context = Game.Field().Runtime().Context();
	REQUIRE(Context.bPlayerControlled);
	CHECK(Read<uint32>(Game.Memory, MapWord) == ForestMap);
	CHECK(Read<uint8>(Game.Memory, PlayerControls) == 1);
	CHECK(Read<uint8>(Game.Memory, BattleMode) == 0);
	CHECK(Read<uint32>(Game.Memory, FieldTrips) == 0);
	CHECK(Read<uint32>(Game.Memory, Party) == Context.PartyCharacters[0]);
	CHECK(Read<uint32>(Game.Memory, Party + 8) == Context.PartyCharacters[2]);
	CHECK(Read<int32>(Game.Memory, SongPlaying) == Game.Sound->FieldMusic().LoadedSong());
	CHECK(Read<uint16>(Game.Memory, UnsavedVariables + 0x10) == Context.Variables.Raw(0x410));
	const std::span<const uint8> Block = Game.Run->Session()->Game().Block();
	std::vector<uint8> Bytes(Block.size());
	REQUIRE(Game.Memory.Read(StateBlock, Bytes) == Block.size());
	CHECK(std::equal(Bytes.begin(), Bytes.end(), Block.begin()));
}

TEST_CASE("Through a battle the console's memory holds its fighters, and its end a moment longer than the battle", "[Achievements][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	constexpr uint16 ForestMap = 15;
	FFollowedRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Play(300);
	const int32 MapSong = Read<int32>(Game.Memory, SongPlaying);
	REQUIRE(MapSong >= 0);

	// The map's first formation attacks, whom a strong party beats in a turn or two.
	Testing::StrengthenParty(Game.Run->Session()->Game());
	FEventContext& Context = Game.Field().Runtime().Context();
	Context.bBattleRequested = true;
	Context.Encounters.bBattleDrawn = true;
	Context.Encounters.Formation = 1;
	Context.Requests.bLeavingField = true;
	for (int32 Frame = 0; Frame < 600 && Game.Run->Loop()->Battle() == nullptr; ++Frame)
	{
		Game.Play(1);
	}
	REQUIRE(Game.Run->Loop()->Battle() != nullptr);
	CHECK(Read<uint8>(Game.Memory, BattleMode) == 0);
	CHECK(Read<uint32>(Game.Memory, MapWord) == ForestMap);
	CHECK(Read<uint32>(Game.Memory, FieldTrips) == 1);
	CHECK(Read<uint8>(Game.Memory, PlayerControls) == 0);
	// The battle's song is not there from one frame to the next.
	CHECK(Read<int32>(Game.Memory, SongPlaying) == -1);

	Game.Play(400);
	REQUIRE(Game.Run->Loop()->Battle() != nullptr);
	CHECK(Read<uint8>(Game.Memory, BattleMode) == 1);
	CHECK(Read<int32>(Game.Memory, SongPlaying) >= 0);
	CHECK(Read<int32>(Game.Memory, SongPlaying) != MapSong);
	CHECK(Read<uint16>(Game.Memory, BattleResult) == 0);
	const FBattleCombatant& Fei = Game.Run->Loop()->Battle()->Runtime().Context().Combatants[0];
	CHECK(Read<uint16>(Game.Memory, Combatants + 0x4C) == Fei.Hp);
	CHECK(Read<uint8>(Game.Memory, Combatants + 0x62) == Fei.Level);

	constexpr FPadState Press{FPadState::Bit(EPadButton::Cross)};
	uint16 End = 0;
	bool bFell = false;
	for (int32 Frame = 0; Frame < 60 * 120 && !bFell; ++Frame)
	{
		Game.Play(1, Frame % 24 < 2 ? Press : FPadState{});
		const uint16 Now = Read<uint16>(Game.Memory, BattleResult);
		bFell = Read<uint8>(Game.Memory, BattleMode) == 0;
		End = bFell ? Now : End;
	}
	REQUIRE(bFell);
	// The end is still to be read as battle mode falls, and gone once the next program runs.
	CHECK(End != 0);
	CHECK(Read<uint32>(Game.Memory, FieldTrips) == 1);
	Game.Play(8);
	CHECK(Read<uint16>(Game.Memory, BattleResult) == 0);
	CHECK(Read<uint32>(Game.Memory, FieldTrips) == 0);
}
