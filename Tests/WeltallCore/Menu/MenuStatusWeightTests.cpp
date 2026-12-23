#include "Game/PlayerSettings.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Menu/MenuProgram.h"
#include "Menu/MenuResources.h"
#include "Support/GameDiscs.h"
#include "Support/MenuOracleRun.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace Weltall;
using namespace Weltall::Testing;
using namespace Weltall::Testing::MenuPad;

namespace
{
	class FHeldSettings final : public IMenuSettings
	{
	public:
		const FPlayerSettings& Settings() const override { return Current; }
		void Change(const FPlayerSettings& Settings) override { Current = Settings; }
		void Keep() override {}

		FPlayerSettings Current;
	};

	/** Fei's weight in the game's state: its kilograms, what food has added and its tenths. */
	constexpr std::size_t FeiWeight = 0x2E3;
	/** The frame on which the Status screen's sheet has settled. */
	constexpr int32 Settled = 160;
	/** Where the sheet has it: its row, from the hundreds' place to the unit's end. */
	constexpr int32 WeightRow = 70;
	constexpr int32 WeightLeft = 80;
	constexpr int32 WeightRight = 144;
	/** "lbs." among the sheet's frames, and the first of its small letters. */
	constexpr int32 PoundsLabel = 0xE7;
	constexpr int32 SmallLetters = 0x24;

	/** The weight's digits and unit as the frame shows them, from left to right. */
	std::string WeightShown(const FMenuFrame& Frame, const FMenuSpriteSheet& Sheet)
	{
		std::vector<std::pair<int32, std::string>> Found;
		const auto Seek = [&](int32 Number, const std::string& Name)
		{
			const std::span<const FMenuSpritePart> Parts = Sheet.Frame(Number);
			REQUIRE_FALSE(Parts.empty());
			for (const FMenuPrimitive& Piece : Frame.Primitives)
			{
				const FMenuCorner& Corner = Piece.Corners[0];
				if (Piece.IsPolygon() && Corner.Y == WeightRow && Corner.X >= WeightLeft && Corner.X < WeightRight && Corner.U == (Parts[0].U & 0xFF)
					&& Corner.V == (Parts[0].V & 0xFF))
				{
					Found.emplace_back(Corner.X, Name);
				}
			}
		};
		for (int32 Digit = 0; Digit < 10; ++Digit)
		{
			Seek(Digit, std::string(1, static_cast<char>('0' + Digit)));
		}
		for (const char Letter : {'k', 'g'})
		{
			Seek(SmallLetters + Letter - 'a', std::string(1, Letter));
		}
		Seek(PoundsLabel, "lbs.");
		std::sort(Found.begin(), Found.end());
		std::string Text;
		for (const auto& [X, Name] : Found)
		{
			Text += Name;
		}
		return Text;
	}
}

TEST_CASE("The Status screen shows a character's weight in pounds or in kilograms", "[Content][Menu]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	const auto Resources = FMenuResources::Load(Disc->Image(), *Index, *Executable);
	REQUIRE(Resources);

	const auto [Unit, Expected] = GENERATE(std::pair{EWeightUnit::Pounds, "1421lbs."}, std::pair{EWeightUnit::Kilograms, "646kg"});
	FHeldSettings Settings;
	Settings.Current.WeightUnit = Unit;
	FMenuScenario Scenario{"status_weight", EMenuMode::Normal, 0, {{0, 45}, {Cross, 2}, {0, 160}}, 200};
	Scenario.Pokes = {{FeiWeight, {64, 0, 6}}};
	int32 Frames = 0;
	std::string Shown;
	RunMenuScenario(*Disc, Scenario, &Settings, [&](const FMenuFrame& Frame, const std::vector<uint8>&, const std::vector<uint8>&)
		{
			if (Frames++ == Settled)
			{
				Shown = WeightShown(Frame, Resources->Sheet());
			}
		});
	CHECK(Shown == Expected);
}
