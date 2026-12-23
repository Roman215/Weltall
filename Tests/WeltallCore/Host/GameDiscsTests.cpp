#include "Foundation/PathText.h"
#include "Foundation/Result.h"
#include "Game/PlayerSettings.h"
#include "Host/GameDiscs.h"
#include "Host/HostNotices.h"
#include "Host/PlayerMods.h"
#include "Menu/MenuDeviceFiles.h"
#include "Menu/MenuProgram.h"
#include "Menu/OptionsText.h"
#include "Support/GameDiscs.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	bool Has(const std::string& Text, std::string_view Part)
	{
		return Text.find(Part) != std::string::npos;
	}
}

TEST_CASE("With no disc there, the player is told where they go and what was not used", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallNoDiscs");
	Folder.Put("Games/Sub/eboot.PBP", "x");
	Folder.Put("Chosen/game.chd", "x");
	std::vector<std::string> Reported;
	FGameDiscs Discs(Folder.Path / "Games", Folder.Path, "", [&Reported](EReport, const std::string& Line) { Reported.push_back(Line); });
	CHECK(Discs.StartDisc() == nullptr);
	CHECK(Discs.OtherDisc() == nullptr);
	CHECK(Discs.Chosen().empty());
	REQUIRE(Reported.size() == 2);
	CHECK(Reported[0].starts_with("Found 0 of the game's discs in "));

	const std::string WithDialog = DiscsMissingText(Discs, nullptr);
	CHECK(WithDialog.starts_with("No Xenogears discs found.\n\n"));
	CHECK(Has(WithDialog, PathText(Folder.Path / "Games")));
	CHECK(Has(WithDialog, "button below"));
	CHECK(Has(WithDialog, "Not used:\n" + PathText(std::filesystem::path("Sub") / "eboot.PBP") + ": This is a PSP eboot"));
	const std::filesystem::path Settings = Folder.Path / "Settings.txt";
	CHECK(Has(DiscsMissingText(Discs, &Settings), PathText(Settings)));
	CHECK(Has(WithDialog, "starts as soon as it finds a disc."));
	CHECK(Has(DiscsMissingText(Discs, nullptr, false), "press \"Look again\":\n" + PathText(Folder.Path / "Games")));
	const std::string InFiles = DiscsMissingInFilesText(Discs);
	CHECK(InFiles.starts_with("No Xenogears discs found.\n\nIn the Files app"));
	CHECK_FALSE(Has(InFiles, PathText(Folder.Path)));
	CHECK(Has(InFiles, "This is a PSP eboot"));

	// Looked for again with nothing new: nothing said. Another folder chosen, written from the program's: looked in, and said.
	Discs.Rescan();
	CHECK(Reported.size() == 2);
	Discs.FollowDiscFolder("Chosen");
	CHECK(Discs.Chosen() == (Folder.Path / "Chosen").lexically_normal());
	CHECK(Reported.size() == 5);
	const std::string WithChosen = DiscsMissingText(Discs, nullptr);
	CHECK(Has(WithChosen, "also looks in your disc folder:\n" + PathText(Folder.Path / "Chosen")));
	CHECK(Has(WithChosen, PathText(Folder.Path / "Chosen" / "game.chd") + ": This isn't a disc image"));
	Discs.FollowDiscFolder("Chosen");
	CHECK(Reported.size() == 5);
}

TEST_CASE("A disc found later is added, and the one the game starts from told", "[Host][Content]")
{
	REQUIRE_DISC(Disc1, EDiscRelease::UsaDisc1);
	const Testing::FTestFolder Folder("WeltallDiscsFound");
	FGameDiscs Discs(Folder.Path / "Games", Folder.Path, "", nullptr);
	CHECK(Discs.StartDisc() == nullptr);
	// The sheet's program wrote a byte order mark before it.
	Folder.Put(std::filesystem::path("Games") / u8"\u30BC\u30CE\u30AE\u30A2\u30B9.cue", Testing::SheetOfDisc(EDiscRelease::UsaDisc1));
	Discs.Rescan();
	const FIso9660* Start = Discs.StartDisc();
	REQUIRE(Start != nullptr);
	CHECK(Discs.OtherDisc() == nullptr);
	CHECK(DiscsFoundText(Discs) == "Found disc 1: \xE3\x82\xBC\xE3\x83\x8E\xE3\x82\xAE\xE3\x82\xA2\xE3\x82\xB9.cue");

	FTransferStatus Status;
	Status.State = ETransferState::Done;
	Status.Files = 2;
	CHECK(DiscsAddedText(Status, Discs).starts_with("Copied 2 files.\n\nDisc 1 added. Add Disc 2 the same way"));
	// Looked for again, it stays the one the game reads.
	Discs.Rescan();
	CHECK(Discs.StartDisc() == Start);
}

TEST_CASE("The language chosen plays where a disc is in it, also once the disc is found later", "[Host][Content]")
{
	REQUIRE_DISC(Usa, EDiscRelease::UsaDisc1);
	REQUIRE_DISC(Japan, EDiscRelease::JapanDisc1);
	const Testing::FTestFolder Folder("WeltallDiscsLanguage");
	Folder.Put("Games/usa.cue", Testing::SheetOfDisc(EDiscRelease::UsaDisc1));
	int32 Reported = 0;
	const auto Report = [&Reported](EReport, const std::string&) { ++Reported; };
	FGameDiscs Discs(Folder.Path / "Games", Folder.Path, "", Report, EDiscLanguage::Japanese);
	CHECK(Discs.Library().PlayedEdition() == EDiscEdition::Usa);
	CHECK(Reported == 1);
	Folder.Put("Games/japan.cue", Testing::SheetOfDisc(EDiscRelease::JapanDisc1));
	Discs.Rescan();
	CHECK(Reported == 2);
	CHECK(Discs.Library().PlayedEdition() == EDiscEdition::Japanese);
	CHECK(Discs.StartDisc() == Discs.Library().Find(EDiscRelease::JapanDisc1));
}

TEST_CASE("What a transfer through the picker comes to is told", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallDiscsPicked");
	const FGameDiscs Discs(Folder.Path / "Games", Folder.Path, "", nullptr);
	const auto Told = [&Discs](EDeviceTransfer Kind, ETransferState State, ETransferFailure Failure, const char* Name, int32 File, int32 Files)
	{
		FTransferStatus Status;
		Status.Kind = Kind;
		Status.State = State;
		Status.Failure = Failure;
		Status.Name = Name;
		Status.File = File;
		Status.Files = Files;
		Status.Copied = 1;
		Status.Total = 4;
		return DiscsAddedText(Status, Discs);
	};
	using enum ETransferState;
	constexpr EDeviceTransfer Images = EDeviceTransfer::Discs;
	constexpr EDeviceTransfer DiscFolder = EDeviceTransfer::DiscFolder;
	CHECK(Told(Images, Idle, ETransferFailure::None, "", 0, 0).empty());
	CHECK(Told(DiscFolder, Copying, ETransferFailure::None, "Discs", 3, 0) == "Scanning Discs: 3 disc files found");
	CHECK(Told(Images, Copying, ETransferFailure::None, "a.bin", 1, 1) == "Copying a.bin: 25%");
	CHECK(Told(Images, Copying, ETransferFailure::None, "a.bin", 2, 3) == "Copying a.bin (file 2 of 3): 25%");
	CHECK(Told(DiscFolder, Failed, ETransferFailure::NoDiscImages, "Discs", 0, 0) == "No new disc images found in Discs.");
	CHECK(Told(Images, Failed, ETransferFailure::NoRoom, "a.bin", 1, 1) == "Couldn't copy a.bin: not enough storage space.");
	CHECK(Told(Images, Failed, ETransferFailure::NoPicker, "", 0, 0) == "Couldn't copy the disc images: this device has no file picker.");
	// Another transfer's state is not the discs'.
	CHECK(Told(EDeviceTransfer::Log, Done, ETransferFailure::None, "", 0, 1).empty());

	FTransferStatus Log;
	Log.Kind = EDeviceTransfer::Log;
	CHECK(LogSavedText(Log).empty());
	Log.State = Done;
	CHECK(LogSavedText(Log) == "Log saved.");
	Log.State = Failed;
	Log.Failure = ETransferFailure::Unwritable;
	CHECK(LogSavedText(Log) == "Couldn't save the log: the file couldn't be written.");
}

TEST_CASE("A stopped game says why, where its log is and which version it was", "[Host]")
{
	const std::filesystem::path Log = "Weltall.log";
	const std::string Stopped = GameStoppedText(FError{"the Menu program is not run yet"}, true, &Log, "9.9");
	CHECK(Stopped.starts_with("The game has stopped.\n\nThe Menu program is not run yet.\n\n"));
	CHECK(Has(Stopped, "Weltall.log\n"));
	CHECK(Has(Stopped, "Your saves are safe."));
	CHECK(Stopped.ends_with("\n\nWeltall 9.9"));
	const std::string CannotStart = GameStoppedText(FError{"No program."}, false, nullptr, "9.9");
	CHECK(CannotStart.starts_with("The game can't start.\n\nNo program.\n\nDetails are in the log. Tap"));
	CHECK_FALSE(Has(CannotStart, "Your saves"));
	const std::string Crashed = GameCrashedText(Log, "Weltall-crash.dmp", "9.9");
	CHECK(Crashed.starts_with("The game has crashed.\n\n"));
	CHECK(Has(Crashed, "Weltall.log\nWeltall-crash.dmp\n"));
	CHECK(Crashed.ends_with("\n\nWeltall 9.9"));
}

TEST_CASE("Without mods the game plays its discs' own files", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallNoMods");
	FPlayerSettings Settings;
	Settings.PerfectWorks.bEnabled = true;
	Settings.Italian.bEnabled = true;
	FPlayerMods Mods(Folder.Path / "Games", Settings, nullptr);
	CHECK(Mods.Folder() == Folder.Path / "Mods");
	const FMenuMods Menu = Mods.MenuMods();
	CHECK_FALSE(Menu.bPerfectWorks);
	CHECK_FALSE(Menu.PerfectWorksInUse.bEnabled);
	CHECK_FALSE(Menu.bItalian);
	CHECK_FALSE(Menu.ItalianInUse.bEnabled);
	CHECK_FALSE(Mods.UsesPerfectWorks());
	CHECK(Mods.PerfectWorksSubtitles()[0] == nullptr);
	Mods.GiveTo(FGameLibrary{});
	Mods.FindAgain();
	CHECK_FALSE(Mods.MenuMods().bPerfectWorks);
}
