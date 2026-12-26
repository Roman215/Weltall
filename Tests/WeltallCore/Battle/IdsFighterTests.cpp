#include "Battle/IdsFighter.h"

#include "Battle/BattleIdsForm.h"
#include "Battle/BattleTables.h"
#include "Battle/Show/BattleSpriteFiles.h"
#include "Foundation/LittleEndian.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <string_view>
#include <vector>

using namespace Weltall;
using namespace Weltall::Testing;

// Id's own fighter read from the System ID mod's program: his attacks after Fei's shared ones, his Deathblows' names.
namespace
{
	constexpr std::size_t RecordSize = FBattleCommand::RecordSize;
	constexpr std::size_t TableSize = FBattleTables::CharacterCommandCount * RecordSize;
	constexpr std::size_t SharedCommands = 13;
	constexpr std::size_t PowerAt = 0x11;

	/** A table whose records differ, as Fei's do. */
	std::vector<uint8> FeisTable()
	{
		std::vector<uint8> Table(TableSize);
		for (std::size_t Command = 0; Command < FBattleTables::CharacterCommandCount; ++Command)
		{
			Table[Command * RecordSize + PowerAt] = static_cast<uint8>(Command + 1);
		}
		return Table;
	}

	/** The mod's program: other code, Id's table (Fei's shared commands, then stronger ones of his own), his figures. */
	std::vector<uint8> Program(const std::vector<uint8>& Feis)
	{
		constexpr std::size_t Table = 64;
		std::vector<uint8> Bytes(Table + Feis.size(), 0x55);
		std::ranges::copy(Feis, Bytes.begin() + Table);
		for (std::size_t Command = SharedCommands; Command < FBattleTables::CharacterCommandCount; ++Command)
		{
			Bytes[Table + Command * RecordSize + PowerAt] = 200;
		}
		Bytes.insert(Bytes.end(), 8, 0x33);
		return Bytes;
	}
}

TEST_CASE("Id's attacks are read from behind Fei's shared ones, wherever the program has them", "[Battle]")
{
	const std::vector<uint8> Feis = FeisTable();
	const std::vector<uint8> Bytes = Program(Feis);
	const std::optional<FIdsFighter> Id = FIdsFighter::Parse(Bytes, Feis);
	REQUIRE(Id);
	CHECK(Id->Attacks[0].Power == 1);
	CHECK(Id->Attacks[SharedCommands - 1].Power == SharedCommands);
	CHECK(Id->Attacks[SharedCommands].Power == 200);
	CHECK(Id->Attacks[FIdsFighter::AttackCount - 1].Power == 200);
	for (const std::vector<uint8>& Name : Id->Names)
	{
		CHECK(Name.empty());
	}
	// A program without the table, or whose table is cut off.
	CHECK_FALSE(FIdsFighter::Parse(std::vector<uint8>(4000, 0x55), Feis));
	CHECK_FALSE(FIdsFighter::Parse(std::span(Bytes).first(Bytes.size() - 100), Feis));
	CHECK_FALSE(FIdsFighter::Parse(Bytes, std::span(Feis).first(100)));
}

TEST_CASE("Id's Deathblows' names are read where they stand beside his table", "[Battle]")
{
	const std::vector<uint8> Feis = FeisTable();
	std::vector<uint8> Bytes = Program(Feis);
	// Where they go and their size, then their offsets (counted with the table's own count before them) and widths.
	Bytes.insert(Bytes.end(), 8, 0);
	const std::size_t Table = Bytes.size();
	constexpr std::size_t Header = 4 + FIdsFighter::DeathblowCount * 4;
	Bytes.resize(Table + Header - 4);
	for (std::size_t Name = 0; Name < FIdsFighter::DeathblowCount; ++Name)
	{
		LittleEndian::WriteU16(Bytes, Table + Name * 2, static_cast<uint16>(Header + Name * 3));
	}
	for (std::size_t Name = 0; Name < FIdsFighter::DeathblowCount; ++Name)
	{
		Bytes.insert(Bytes.end(), {0x20, static_cast<uint8>(0x30 + Name), 0});
	}
	const std::optional<FIdsFighter> Id = FIdsFighter::Parse(Bytes, Feis);
	REQUIRE(Id);
	CHECK(Id->Names[0] == std::vector<uint8>{0x20, 0x30, 0});
	CHECK(Id->Names[9] == std::vector<uint8>{0x20, 0x39, 0});
	// An offset past the table leaves every name to the name tables.
	LittleEndian::WriteU16(Bytes, Table + 4, 0x7000);
	const std::optional<FIdsFighter> Broken = FIdsFighter::Parse(Bytes, Feis);
	REQUIRE(Broken);
	CHECK(Broken->Names[0].empty());
}

TEST_CASE("Only the System ID mod's discs have a fighter of Id's own, with his sprite and attacks", "[Battle][Content]")
{
	const auto Load = [](const FIso9660& Disc, bool bExpected)
	{
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		const TResult<FBattleTables> Tables = FBattleTables::Load(Disc.Image(), *Index);
		REQUIRE(Tables);
		REQUIRE((Tables->IdsFighter() != nullptr) == bExpected);
		if (!bExpected)
		{
			return;
		}
		const TResult<FBattleSpriteFiles> Files = FBattleSpriteFiles::Load(Disc.Image(), *Index);
		REQUIRE(Files);
		const TResult<FBattleSpriteFile> Sprite = Files->ReadCharacterSprite(FBattleSpriteFiles::IdsFighter);
		REQUIRE(Sprite);
		// The story's Id's 37 animations, and the attack file's.
		CHECK(Sprite->Sprite().AnimationCount(Sprite->Sprite().Tables()) == 37);
		REQUIRE(Files->ReadAttacks(FBattleSpriteFiles::IdsFighter));
	};
	SECTION("the USA release")
	{
		REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
		Load(*Disc, false);
	}
	SECTION("the mod's first")
	{
		REQUIRE_SYSTEM_ID_DISC(Disc, EDiscRelease::UsaDisc1);
		Load(*Disc, true);
	}
	SECTION("the mod's second")
	{
		REQUIRE_SYSTEM_ID_DISC(Disc, EDiscRelease::UsaDisc2);
		Load(*Disc, true);
	}
}
