#include "Field/FieldMap.h"
#include "Media/DiscIdentification.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Menu/MenuResources.h"
#include "Menu/MenuSpriteSheet.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"
#include "Support/MenuOracleRun.h"
#include "Text/MessageTable.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <set>
#include <span>
#include <utility>
#include <vector>

using namespace Weltall;

// The German translation (Helsionium, 1.03-final), as its players have it: the USA's discs with its patches applied. The
// folder WELTALL_GERMAN_GAMES names holds them.

namespace
{
	constexpr std::array<std::pair<EDiscRelease, int32>, 2> DiscNumbers{std::pair{EDiscRelease::UsaDisc1, 1}, std::pair{EDiscRelease::UsaDisc2, 2}};
}

TEST_CASE("The German translation's discs play as their USA releases, patched", "[Media][Content]")
{
	for (const auto& [Release, Number] : DiscNumbers)
	{
		REQUIRE_GERMAN_DISC(Disc, Release);
		const TResult<FDiscIdentity> Identity = IdentifyDisc(*Disc);
		REQUIRE(Identity);
		CHECK(Identity->Release == Release);
		CHECK(Identity->DiscNumber == Number);
		CHECK(Identity->bPatched);
		CHECK_FALSE(Identity->bJapaneseCommands);
	}
}

TEST_CASE("A number's digits and signs are the font's own on the German translation's discs too", "[Text][Content]")
{
	constexpr int32 FirstNarrowDigit = 16;
	constexpr int32 Minus = 26;
	constexpr int32 Plus = 27;
	const auto Check = [](const FIso9660& Disc)
	{
		const FMesNameTables Names = Testing::LoadMesResident(Disc).NameTables;
		const auto Code = [&Names](int32 Glyph)
		{
			const std::span<const uint8> Entry = Names.NumberGlyphEntry(Glyph);
			REQUIRE(Entry.size() == 2);
			CHECK(Entry[0] == 0);
			return static_cast<int32>(Entry[1]);
		};
		for (int32 Digit = 0; Digit < 10; ++Digit)
		{
			CHECK(Code(FirstNarrowDigit + Digit) == 0x16 + Digit);
		}
		CHECK(Code(Minus) == 0x13);
		CHECK(Code(Plus) == 0x11);
	};
	SECTION("the USA's")
	{
		REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
		Check(*Disc);
	}
	SECTION("the German translation's")
	{
		REQUIRE_GERMAN_DISC(Disc, EDiscRelease::UsaDisc1);
		Check(*Disc);
	}
}

TEST_CASE("Every map of the German translation loads with its messages", "[Field][Content]")
{
	/** Each map's messages; -1 where the disc has no map of that number. */
	const auto Census = [](const FIso9660& Disc)
	{
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		std::vector<int32> Messages;
		for (int32 Number = 0; Number < FieldMapCount; ++Number)
		{
			const auto Archive = LoadFieldArchive(Disc.Image(), *Index, Number);
			if (!Archive)
			{
				Messages.push_back(-1);
				continue;
			}
			INFO("map " << Number);
			const auto Table = FMessageTable::Parse(Archive->Section(EFieldSection::Messages));
			REQUIRE(Table);
			Messages.push_back(static_cast<int32>(Table->Count()));
		}
		return Messages;
	};
	REQUIRE_DISC(Usa, EDiscRelease::UsaDisc1);
	const std::vector<int32> Original = Census(*Usa);
	for (const auto& [Release, Number] : DiscNumbers)
	{
		REQUIRE_GERMAN_DISC(Disc, Release);
		REQUIRE_DISC(Own, Release);
		const std::vector<int32> OwnMaps = Census(*Own);
		const std::vector<int32> German = Census(*Disc);
		for (std::size_t Map = 0; Map < Original.size(); ++Map)
		{
			INFO("disc " << Number << ", map " << Map);
			// Its second disc holds most of the first's maps too.
			if (German[Map] != -1 || OwnMaps[Map] != -1)
			{
				CHECK(German[Map] == Original[Map]);
			}
		}
	}
}

TEST_CASE("The German translation's menus weigh in kilograms, and Weltall's Options is lettered as their commands are, without an outline", "[Menu][Content]")
{
	REQUIRE_GERMAN_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	const auto Resources = FMenuResources::Load(Disc->Image(), *Index, *Executable);
	REQUIRE(Resources);
	CHECK(Resources->WeighsInKilograms());
	constexpr int32 OptionsFrame = 0x202;
	const std::span<const FMenuSpritePart> Parts = Resources->Sheet().Frame(OptionsFrame);
	REQUIRE(Parts.size() == 1);
	const FMenuSheetPicture* Word = Resources->Sheet().Picture(Parts.front().Picture);
	REQUIRE(Word != nullptr);
	CHECK(std::set<uint16>(Word->Texels.begin(), Word->Texels.end()).size() == 2);
	// A free column between any two letters, so they do not run into each other.
	int32 Free = 0;
	for (int32 Column = 1; Column + 1 < Word->Width; ++Column)
	{
		bool bInked = false;
		for (int32 Row = 0; Row < Word->Height; ++Row)
		{
			bInked |= Word->Texels[static_cast<std::size_t>(Row * Word->Width + Column)] != 0;
		}
		Free += bInked ? 0 : 1;
	}
	CHECK(Free >= 6);
}

TEST_CASE("Member Change writes HP and EP in a translation's own words with the fix", "[Menu][Content]")
{
	constexpr int32 LetterP = 0x19;
	constexpr int32 Slash = 0x3E;
	const auto Labels = [](const FIso9660& Disc, bool bFixed)
	{
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		const auto Resources = FMenuResources::Load(Disc.Image(), *Index, *Executable);
		REQUIRE(Resources);
		const std::array<int32, 9> Frames = Resources->MemberPanelLabels(bFixed);
		return std::vector<int32>(Frames.begin() + 3, Frames.end());
	};
	SECTION("the USA's: HP, and MP or EP")
	{
		REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
		CHECK(Labels(*Disc, false) == std::vector<int32>{0x11, LetterP, Slash, 0x16, LetterP, Slash});
		CHECK(Labels(*Disc, true) == std::vector<int32>{0x11, LetterP, Slash, 0x0E, LetterP, Slash});
	}
	SECTION("the German: KP and ÄP, as its other screens")
	{
		REQUIRE_GERMAN_DISC(Disc, EDiscRelease::UsaDisc1);
		CHECK(Labels(*Disc, true) == std::vector<int32>{0x14, LetterP, Slash, 0x2A, 0x2B, Slash});
	}
	SECTION("the French, which has PV and PE there itself")
	{
		REQUIRE_PATCHED_DISC(Disc, EDiscRelease::UsaDisc1);
		CHECK(Labels(*Disc, true) == Labels(*Disc, false));
	}
}

TEST_CASE("Enter Name's button words stay on the screen in German", "[Menu][Content]")
{
	REQUIRE_GERMAN_DISC(Disc, EDiscRelease::UsaDisc1);
	const Testing::FMenuScenario Scenario{"name_german", EMenuMode::EnterName, 0, {{0, 60}}, 60};
	int32 Words = 0;
	Testing::RunMenuScenario(*Disc, Scenario, nullptr, [&Words](const FMenuFrame& Frame, const std::vector<uint8>&, const std::vector<uint8>&)
	{
		for (const FMenuPrimitive& Quad : Frame.Primitives)
		{
			// The rows of the two buttons and their words, right of the name's window.
			const FMenuCorner& Corner = Quad.Corners[0];
			if ((Corner.Y == 0xB6 || Corner.Y == 0xC6) && Corner.X >= 0xD0 && Corner.X < 320)
			{
				++Words;
				CHECK(Quad.Corners[1].X <= 320);
			}
		}
	});
	CHECK(Words > 0);
}
