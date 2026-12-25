#include "Battle/BattleEvent.h"
#include "Field/FieldMap.h"
#include "Media/DiscIdentification.h"
#include "Media/DiscLanguage.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"
#include "Text/MessageTable.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <utility>

using namespace Weltall;

// The System ID mod (HexBreaker), as its players have it: the USA's discs patched with its program and files, in the
// folder WELTALL_SYSTEM_ID_GAMES names.

namespace
{
	constexpr std::array<std::pair<EDiscRelease, int32>, 2> DiscNumbers{std::pair{EDiscRelease::UsaDisc1, 1}, std::pair{EDiscRelease::UsaDisc2, 2}};
	/** Disc 2 holds maps 16, 194 and 305 as well, which are empty on the USA's. */
	constexpr int32 Disc2Maps = 208;
}

TEST_CASE("The System ID mod's discs play as their USA releases, patched, in English", "[Media][Content]")
{
	for (const auto& [Release, Number] : DiscNumbers)
	{
		REQUIRE_SYSTEM_ID_DISC(Disc, Release);
		const TResult<FDiscIdentity> Identity = IdentifyDisc(*Disc);
		REQUIRE(Identity);
		CHECK(Identity->Release == Release);
		CHECK(Identity->DiscNumber == Number);
		CHECK(Identity->bPatched);
		CHECK_FALSE(Identity->bJapaneseCommands);
		CHECK_FALSE(Identity->bUsaProgram);
		CHECK(LanguageOfText(*Disc) == EDiscLanguage::English);
	}
}

TEST_CASE("Every map of the System ID mod's discs loads, its movies have their subtitles and its battle events their own layout", "[Field][Content]")
{
	for (const auto& [Release, Number] : DiscNumbers)
	{
		INFO("disc " << Number);
		REQUIRE_SYSTEM_ID_DISC(Disc, Release);
		const auto Executable = ReadBootExecutable(*Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		// The Japanese voices are its movies' too, so their lines are drawn.
		CHECK(Index->MovieSubtitles().Entries().size() == (Number == 1 ? 8 : 3));
		int32 Maps = 0;
		for (int32 Map = 0; Map < FieldMapCount; ++Map)
		{
			const auto Archive = LoadFieldArchive(Disc->Image(), *Index, Map);
			if (Archive)
			{
				INFO("map " << Map);
				CHECK(FMessageTable::Parse(Archive->Section(EFieldSection::Messages)));
				++Maps;
			}
		}
		CHECK(Maps == (Number == 1 ? FieldMapCount : Disc2Maps));
		const auto Events = FBattleEventArchive::Load(Disc->Image(), *Index);
		REQUIRE(Events);
		CHECK(Events->Layout() == EBattleMessageLayout::PerfectWorks);
	}
}
