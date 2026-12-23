#include "Media/DiscAssets.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Mods/PerfectWorks.h"
#include "Support/GameDiscs.h"
#include "Text/MesFontSheet.h"
#include "Text/MesResident.h"

#include <catch_amalgamated.hpp>

#include <fstream>

using namespace Weltall;

TEST_CASE("Perfect Works scripts load their own punctuation font on both discs", "[Text][Content][Mods]")
{
	const auto Release = FPerfectWorksRelease::Find(std::filesystem::path(WELTALL_GAMES_DIR).parent_path() / "Mods" / "PerfectWorks");
	if (!Release || Release->Version() != "0.11.4")
	{
		WARN("Perfect Works Build 0.11.4 not found in Mods/PerfectWorks");
		return;
	}
	for (const EDiscRelease DiscRelease : {EDiscRelease::UsaDisc1, EDiscRelease::UsaDisc2})
	{
		REQUIRE_DISC(Disc, DiscRelease);
		const auto Executable = ReadBootExecutable(*Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		const auto Original = LoadMesResident(Disc->Image(), *Index, *Executable);
		REQUIRE(Original);
		for (const bool bParty : {false, true})
		{
			for (const bool bStory : {false, true})
			{
				INFO("disc " << DiscNumberOfRelease(DiscRelease) << ", party " << bParty << ", story " << bStory);
				FPerfectWorksOptions Options;
				Options.bEnabled = true;
				Options.bRebalancedParty = bParty;
				Options.bStoryMode = bStory;
				const auto Files = Release->Files(Options, DiscNumberOfRelease(DiscRelease));
				const Testing::FModFilesGiven Mods(*Disc, FDiscModFiles::Make(*Index, DiscNumberOfRelease(DiscRelease), Files));
				const auto Text = LoadMesResident(Disc->Image(), *Index, *Executable);
				REQUIRE(Text);
				for (const uint8 Code : {uint8{0x62}, uint8{0x64}})
				{
					CHECK(Text->Font.Rows({0, Code}) != Original->Font.Rows({0, Code}));
				}
				CHECK(Text->Font.WidthUnits({0, 0x62}) == 2);
				CHECK(Text->Font.WidthUnits({0, 0x64}) == 3);
			}
		}
	}
}

TEST_CASE("Disabling external font overrides restores Perfect Works punctuation at startup", "[Text][Content][Mods][Assets]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Release = FPerfectWorksRelease::Find(std::filesystem::path(WELTALL_GAMES_DIR).parent_path() / "Mods" / "PerfectWorks");
	if (!Release || Release->Version() != "0.11.4")
	{
		WARN("Perfect Works Build 0.11.4 not found in Mods/PerfectWorks");
		return;
	}
	FIso9660 Game = *Disc;
	Game.Image().UseDiscAlone();
	const auto Executable = ReadBootExecutable(Game);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	const auto Original = LoadMesResident(Game.Image(), *Index, *Executable);
	REQUIRE(Original);
	const FIndexRecord* FontFile = Index->Find(1, 6);
	REQUIRE(FontFile);
	const auto FontBytes = ReadFileSectors(Game.Image(), *FontFile);
	REQUIRE(FontBytes);
	FPerfectWorksOptions Options;
	Options.bEnabled = true;
	Game.Image().SetModFiles(FDiscModFiles::Make(*Index, 1, Release->Files(Options, 1)));
	const auto Modded = LoadMesResident(Game.Image(), *Index, *Executable);
	REQUIRE(Modded);
	struct FFolder
	{
		std::filesystem::path Path = std::filesystem::temp_directory_path() / "WeltallPerfectWorksFontOverrides";
		~FFolder() { std::filesystem::remove_all(Path); }
	} Folder;
	for (const bool bSheet : {false, true})
	{
		INFO((bSheet ? "font sheet" : "native font file"));
		const auto Store = FDiscAssetStore::Open(Folder.Path / (bSheet ? "sheet" : "native"), "usa.disc1", Game.Image(), *Index);
		REQUIRE(Store);
		if (bSheet)
		{
			const auto Picture = MesFontSheet::Picture(Original->Font);
			const auto Sheet = FMesFontSheet::Read({}, &Picture, nullptr);
			REQUIRE(Sheet);
			(*Store)->SetFontSheet(*Sheet);
		}
		else
		{
			const auto File = (*Store)->AssetPath(*FontFile);
			std::filesystem::create_directories(File.parent_path());
			std::ofstream Output(File, std::ios::binary);
			Output.write(reinterpret_cast<const char*>(FontBytes->data()), static_cast<std::streamsize>(FontBytes->size()));
			REQUIRE(Output.good());
		}
		Game.Image().SetAssetStore(*Store);
		for (const bool bEnabled : {true, false})
		{
			(*Store)->SetEnabled(bEnabled);
			const auto Text = LoadMesResident(Game.Image(), *Index, *Executable);
			REQUIRE(Text);
			for (const uint8 Code : {uint8{0x62}, uint8{0x64}})
			{
				CHECK(Text->Font.Rows({0, Code}) == (bEnabled ? Original->Font : Modded->Font).Rows({0, Code}));
			}
		}
	}
}
