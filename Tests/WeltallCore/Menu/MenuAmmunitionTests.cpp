#include "Support/GameDiscs.h"
#include "Support/MenuOracleRun.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;
using namespace Weltall::Testing;
using namespace Weltall::Testing::MenuPad;

namespace
{
	constexpr std::size_t AmmunitionCountsOffset = 0x2286;
	constexpr std::size_t StoryFlagsOffset = 0x22B6;
	constexpr std::size_t BillyRecord = 0x26C + 4 * 0xA4;
	constexpr std::size_t RenmazuoRecord = 0x978 + 5 * 0xA4;

	FMenuScenario ReloadScenario(bool bGear, int32 Gun, uint8 Shots, bool bCancel = false)
	{
		FMenuScenario Scenario{"ammunition_reload", EMenuMode::Normal, 0, {{0, 45}}, 400};
		for (int32 Step = 0; Step < (bGear ? 4 : 1); ++Step)
		{
			Scenario.Pad.insert(Scenario.Pad.end(), {{Down, 2}, {0, 4}});
		}
		Scenario.Pad.insert(Scenario.Pad.end(), {{Cross, 2}, {0, 80}});
		if (bGear)
		{
			Scenario.Pad.insert(Scenario.Pad.end(), {{Cross, 2}, {0, 20}});
		}
		Scenario.Pad.insert(Scenario.Pad.end(), {{Right, 2}, {0, 8}});
		for (int32 Step = 0; Step < (Gun == 0 ? 0 : (bGear ? 1 : 3)); ++Step)
		{
			Scenario.Pad.insert(Scenario.Pad.end(), {{Down, 2}, {0, 6}});
		}
		Scenario.Pad.insert(Scenario.Pad.end(), {{Cross, 2}, {0, 10}, {bCancel ? Circle : Cross, 2}, {0, 20}});
		const std::size_t Counts = bGear ? StoryFlagsOffset : AmmunitionCountsOffset;
		const std::size_t GunAt = bGear ? RenmazuoRecord + 0x04 : BillyRecord + 0x6F;
		Scenario.Pokes = {{0x1D34, {4, 0, 2}}, {0x1D30, {0xFF, 0x07, 0xFF, 0x07}},
			{std::size_t{bGear ? 0x20BCu : 0x1D38u}, {20, 20}}, {std::size_t{bGear ? 0x2120u : 0x1D9Cu}, {50, 57}},
			{GunAt, {50, 69, 69, 57}}, {Counts + 50, {Shots}}, {Counts + 57, {Shots}}};
		Scenario.Options = FMenuOptions();
		return Scenario;
	}
}

TEST_CASE("Billy reloads either gun from one spare box without changing a full load", "[Content][Menu]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const bool bGear = GENERATE(false, true);
	const int32 Gun = GENERATE(0, 3);
	const uint8 Shots = GENERATE(uint8{0}, uint8{6}, uint8{100});
	CAPTURE(bGear, Gun, Shots);
	const FMenuRun Run = RunMenuScenario(*Disc, ReloadScenario(bGear, Gun, Shots));
	const uint8 Ammunition = Gun == 0 ? 50 : 57;
	const std::size_t Counts = bGear ? StoryFlagsOffset : AmmunitionCountsOffset;
	const std::size_t InventoryCounts = bGear ? 0x20BC : 0x1D38;
	CHECK(Run.Game.Block()[Counts + Ammunition] == 100);
	CHECK(Run.Game.Block()[InventoryCounts + (Gun == 0 ? 0 : 1)] == (Shots == 100 ? 20 : 19));
	CHECK(Run.Game.Block()[Counts + (Gun == 0 ? 57 : 50)] == Shots);
}

TEST_CASE("Cancelling Billy's reload preserves his partial load and spare boxes", "[Content][Menu]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const bool bGear = GENERATE(false, true);
	const FMenuRun Run = RunMenuScenario(*Disc, ReloadScenario(bGear, 0, 6, true));
	CHECK(Run.Game.Block()[(bGear ? StoryFlagsOffset : AmmunitionCountsOffset) + 50] == 6);
	CHECK(Run.Game.Block()[bGear ? 0x20BC : 0x1D38] == 20);
}
