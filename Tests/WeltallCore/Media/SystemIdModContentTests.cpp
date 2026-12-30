#include "Battle/BattleEvent.h"
#include "Battle/BattleTables.h"
#include "Field/FieldMap.h"
#include "Game/GameState.h"
#include "Media/DiscIdentification.h"
#include "Media/DiscLanguage.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Mods/GameMods.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"
#include "Text/MessageTable.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <span>
#include <vector>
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

TEST_CASE("The System ID mod's Id keeps his commands and his Deathblows' names with Perfect Works Build's script and its rebalanced party", "[Media][Content]")
{
	constexpr int32 GrownEmeralda = 10;
	constexpr std::size_t FeisLastAccessory = 0x26C + 0x76;
	constexpr uint8 ModsAccessory = 144;
	const FFoundMods Mods = FindMods(std::filesystem::path(WELTALL_GAMES_DIR).parent_path() / "Mods");
	if (!Mods.PerfectWorks)
	{
		WARN("Perfect Works Build not found in Mods/");
		return;
	}
	for (const auto& [Release, Number] : DiscNumbers)
	{
		INFO("disc " << Number);
		REQUIRE_SYSTEM_ID_DISC(Disc, Release);
		const auto Executable = ReadBootExecutable(*Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		const auto NameOf = [&]
		{
			const FMesResident Resident = Testing::LoadMesResident(*Disc);
			const std::span<const uint8> Name = Resident.NameTables.String(GrownEmeralda, 0);
			return std::vector<uint8>(Name.begin(), Name.end());
		};
		const std::vector<uint8> Own = NameOf();
		FPerfectWorksOptions Options;
		Options.bEnabled = true;
		REQUIRE_FALSE(ApplyMods(*Testing::SystemIdLibrary(), Mods, Options));
		const auto Tables = FBattleTables::Load(Disc->Image(), *Index);
		const std::vector<uint8> WithScript = NameOf();
		Options.bRebalancedParty = true;
		REQUIRE_FALSE(ApplyMods(*Testing::SystemIdLibrary(), Mods, Options));
		const bool bRebalanced = Disc->Image().ModChanges().bPerfectWorksRebalance;
		const auto Rebalanced = FBattleTables::Load(Disc->Image(), *Index);
		const FMesResident ModText = Testing::LoadMesResident(*Disc);
		const auto NewGame = LoadNewGameState(Disc->Image(), *Index, ModText.NameTables);
		REQUIRE_FALSE(ApplyMods(*Testing::SystemIdLibrary(), {}, {}));
		REQUIRE(Tables);
		CHECK(Tables->IdsFighter() != nullptr);
		CHECK(WithScript == Own);
		if (!bRebalanced)
		{
			WARN("this Perfect Works Build's rebalance is not used");
			continue;
		}
		REQUIRE(Rebalanced);
		// A new game gives Fei the accessory the mod's own discs do.
		REQUIRE(NewGame);
		CHECK(NewGame->Block()[FeisLastAccessory] == ModsAccessory);
		REQUIRE(Rebalanced->IdsFighter() != nullptr);
		for (std::size_t Attack = 0; Attack < FIdsFighter::AttackCount; ++Attack)
		{
			CHECK(Rebalanced->IdsFighter()->Attacks[Attack].Power == Tables->IdsFighter()->Attacks[Attack].Power);
		}
		// The name's own characters: the disc's tables pad it.
		const std::vector<uint8>& Name = Rebalanced->IdsFighter()->Names[0];
		REQUIRE(Name.size() > 1);
		if (Number == 1)
		{
			CHECK(std::equal(Name.begin(), Name.end() - 1, Own.begin(), Own.begin() + static_cast<std::ptrdiff_t>(std::min(Own.size(), Name.size() - 1))));
		}
	}
}
