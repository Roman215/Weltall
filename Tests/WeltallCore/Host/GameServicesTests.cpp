#include "Host/GameServices.h"
#include "Host/GameDiscs.h"
#include "Host/PlayerMods.h"
#include "Host/SettingsKeeper.h"
#include "Support/GameDiscs.h"
#include "Support/PlayedRun.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

namespace
{
	/** The settings' controls once a run of Release has its host's services. */
	void CheckControlsOf(EDiscRelease Release, bool bJapaneseCommands)
	{
		REQUIRE_DISC(Disc, Release);
		const Testing::FTestFolder Folder("WeltallServices");
		Folder.Put("Games/disc.cue", Testing::SheetOfDisc(Release));
		const FReportLine Quiet = [](EReport, const std::string&) {};
		FSettingsKeeper Settings(Folder.Path / "Settings.txt", Quiet);
		FGameDiscs Discs(Folder.Path / "Games", Folder.Path, "", Quiet);
		const FPlayerMods Mods(Folder.Path / "Games", Settings.Settings(), Quiet);
		Testing::FPlayedRun Game(*Disc);
		REQUIRE_FALSE(Game.Run->PowerOn());
		FGameServices Services;
		Services.Settings = &Settings;
		Services.Discs = &Discs;
		Services.Mods = &Mods;
		GiveServices(*Game.Run, std::move(Services));
		CHECK(Settings.PlayedControls() == FControlBindings::Defaults().ForGame(bJapaneseCommands));
	}
}

TEST_CASE("A game started has the player's controls as its disc reads them", "[Host][Content]")
{
	SECTION("the USA release") { CheckControlsOf(EDiscRelease::UsaDisc1, false); }
	SECTION("the Japanese release") { CheckControlsOf(EDiscRelease::JapanDisc1, true); }
}
