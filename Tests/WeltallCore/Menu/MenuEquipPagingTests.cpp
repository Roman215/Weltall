#include "Game/CharacterEquipment.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"
#include "Support/MenuOracleRun.h"

#include <catch_amalgamated.hpp>

#include <vector>

using namespace Weltall;
using namespace Weltall::Testing;
using namespace Weltall::Testing::MenuPad;

namespace
{
	/** The accessories' inventory in the game's state: counts, then ids. */
	constexpr std::size_t AccessoryCounts = 0x1e00;
	constexpr std::size_t AccessoryIds = 0x1ec8;
	constexpr int32 Stocked = 30;
	constexpr uint8 Count = 5;
	constexpr int32 Fei = 0;

	/** The first accessories Fei can wear that belong to no class (armor, helmet), which any slot takes. */
	std::vector<uint8> FeisAccessories(const FEquipmentTables& Tables, int32 Wanted)
	{
		std::vector<uint8> Found;
		for (int32 Id = 1; Id < 256 && static_cast<int32>(Found.size()) < Wanted; ++Id)
		{
			const std::span<const uint8> Accessory = Tables.Accessory(static_cast<uint8>(Id));
			if (Accessory.size() >= FEquipmentTables::RecordSize && (Accessory[0] >> Fei & 1) != 0 && Accessory[0x0E] == 0 && Accessory[0x0F] == 0)
			{
				Found.push_back(static_cast<uint8>(Id));
			}
		}
		return Found;
	}
}

TEST_CASE("L1 and R1 turn an open Equip list a page at a time, to its first or last candidate at the ends", "[Content][Menu]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	const auto Tables = FEquipmentTables::Load(Disc->Image(), *Index);
	REQUIRE(Tables);
	const std::vector<uint8> Accessories = FeisAccessories(*Tables, Stocked);
	REQUIRE(Accessories.size() == Stocked);
	// Thirty accessories Fei can wear, after the list's empty entry: 31 candidates, the last top row 23.
	struct FCase
	{
		std::vector<std::pair<uint16, int32>> Paging;
		int32 Chosen;
	};
	const FCase Case = GENERATE(
		// Two pages down, one back up, a row down: the ninth slot.
		FCase{{{R1, 2}, {0, 6}, {R1, 2}, {0, 6}, {L1, 2}, {0, 6}, {Down, 2}, {0, 6}}, 8},
		// Past the end: the last slot.
		FCase{{{R1, 2}, {0, 6}, {R1, 2}, {0, 6}, {R1, 2}, {0, 6}, {R1, 2}, {0, 6}, {R1, 2}, {0, 6}}, Stocked - 1});
	// Fei's Equip screen, his first accessory's list open, the paging, the candidate confirmed, the menu left.
	std::vector<std::pair<uint16, int32>> Pad{{0, 45}, {Down, 2}, {0, 4}, {Cross, 2}, {0, 60}, {Down, 2}, {0, 6}, {Cross, 2}, {0, 12}};
	Pad.insert(Pad.end(), Case.Paging.begin(), Case.Paging.end());
	Pad.insert(Pad.end(), {{Cross, 2}, {0, 20}, {Circle, 2}, {0, 60}, {Circle, 2}, {0, 60}, {Circle, 2}, {0, 40}});
	FMenuScenario Scenario{"equip_paging", EMenuMode::Normal, 0, Pad, 420};
	Scenario.Pokes = {
		{AccessoryCounts, std::vector<uint8>(Stocked, Count)},
		{AccessoryIds, Accessories},
	};
	const FMenuRun Run = RunMenuScenario(*Disc, Scenario);
	const auto Block = Run.Game.Block();
	// The one worn before goes back into its slot, one more.
	for (int32 Slot = 0; Slot < Stocked; ++Slot)
	{
		INFO("Inventory slot " << Slot);
		const uint8 Kept = Block[AccessoryCounts + static_cast<std::size_t>(Slot)];
		CHECK((Slot == Case.Chosen ? Kept == Count - 1 : Kept >= Count));
	}
}
