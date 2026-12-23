#include "Game/GameState.h"
#include "Support/GameDiscs.h"
#include "Support/MenuOracleRun.h"

#include <catch_amalgamated.hpp>

#include <vector>

using namespace Weltall;
using namespace Weltall::Testing;
using namespace Weltall::Testing::MenuPad;

// Square on the Items list, and in an open Equip list, puts the inventory it shows in the order of the game's tables.
namespace
{
	/** The items' and the accessories' inventories in the game's state: counts, then ids. */
	constexpr std::size_t ItemCounts = 0x1f90;
	constexpr std::size_t ItemIds = 0x2026;
	constexpr std::size_t AccessoryCounts = 0x1e00;
	constexpr std::size_t AccessoryIds = 0x1ec8;
	constexpr std::size_t FeisFirstAccessory = 0x26C + 0x74;

	std::vector<uint8> Bytes(const FGameState& Game, std::size_t Offset, std::size_t Count)
	{
		const auto Block = Game.Block();
		return {Block.begin() + static_cast<std::ptrdiff_t>(Offset), Block.begin() + static_cast<std::ptrdiff_t>(Offset + Count)};
	}
}

TEST_CASE("An inventory list is sorted by the items' numbers, the empty slots after them", "[Menu]")
{
	FGameState Game;
	const std::span<uint8> Items = Game.InventoryItems(0);
	const std::span<uint8> Counts = Game.InventoryCounts(0);
	// A gap, a slot whose last item was taken, one the menus have not cleared yet, the same item twice, and the last slot.
	const std::vector<std::pair<uint8, uint8>> Held{{76, 1}, {0, 0}, {2, 9}, {0xFF, 0}, {30, 4}, {5, 0}, {2, 3}};
	for (std::size_t Slot = 0; Slot < Held.size(); ++Slot)
	{
		Items[Slot] = Held[Slot].first;
		Counts[Slot] = Held[Slot].second;
	}
	Items.back() = 1;
	Counts.back() = 99;
	Game.InventoryItems(1)[0] = 7;
	Game.SortInventory(0);
	CHECK(std::vector<uint8>(Items.begin(), Items.begin() + 7) == std::vector<uint8>{1, 2, 2, 30, 76, 0, 0});
	CHECK(std::vector<uint8>(Counts.begin(), Counts.begin() + 7) == std::vector<uint8>{99, 9, 3, 4, 1, 0, 0});
	CHECK(Items.back() == 0);
	CHECK(Counts.back() == 0);
	CHECK(Game.InventoryItems(1)[0] == 7);
}

TEST_CASE("Square sorts the Items list", "[Content][Menu]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	// Items opened from the arc, one picked up, Square, and out.
	FMenuScenario Scenario{"items_sorted", EMenuMode::Normal, 0,
		{{0, 45}, {Down, 2}, {0, 4}, {Down, 2}, {0, 4}, {Cross, 2}, {0, 60}, {Cross, 2}, {0, 6}, {Square, 2}, {0, 20}, {Circle, 2}, {0, 60}, {Circle, 2}, {0, 40}},
		320};
	Scenario.Pokes = {
		{ItemCounts, {3, 0, 7, 1, 2}},
		{ItemIds, {21, 0, 4, 1, 9}},
	};
	const FMenuRun Run = RunMenuScenario(*Disc, Scenario);
	CHECK(Bytes(Run.Game, ItemIds, 5) == std::vector<uint8>{1, 4, 9, 21, 0});
	CHECK(Bytes(Run.Game, ItemCounts, 5) == std::vector<uint8>{1, 7, 2, 3, 0});
}

TEST_CASE("Square sorts an open Equip list, the cursor staying on its candidate", "[Content][Menu]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	// Fei's Equip screen, his first accessory's list open, down past the empty entry to the first held, Square, and confirmed.
	FMenuScenario Scenario{"equip_sorted", EMenuMode::Normal, 0,
		{{0, 45}, {Down, 2}, {0, 4}, {Cross, 2}, {0, 60}, {Down, 2}, {0, 6}, {Cross, 2}, {0, 12}, {Down, 2}, {0, 6}, {Square, 2}, {0, 20}, {Cross, 2}, {0, 20},
			{Circle, 2}, {0, 60}, {Circle, 2}, {0, 40}},
		400};
	// Everyone's accessories (records 100 to 103), the highest first.
	Scenario.Pokes = {
		{AccessoryCounts, {5, 5, 5, 5}},
		{AccessoryIds, {103, 101, 102, 100}},
		{FeisFirstAccessory, {0}},
	};
	const FMenuRun Run = RunMenuScenario(*Disc, Scenario);
	CHECK(Bytes(Run.Game, AccessoryIds, 4) == std::vector<uint8>{100, 101, 102, 103});
	CHECK(Bytes(Run.Game, AccessoryCounts, 4) == std::vector<uint8>{5, 5, 5, 4});
	CHECK(Bytes(Run.Game, FeisFirstAccessory, 1) == std::vector<uint8>{103});
}
