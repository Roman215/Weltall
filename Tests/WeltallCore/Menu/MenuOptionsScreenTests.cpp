#include "Game/PlayerSettings.h"
#include "Media/PsxExecutable.h"
#include "Menu/MenuCardAccess.h"
#include "Menu/MenuPlay.h"
#include "Menu/MenuSettingsPages.h"
#include "Menu/MenuAssetPages.h"
#include "Menu/MenuDeviceFiles.h"
#include "Menu/OptionsText.h"
#include "Host/PlayerTyping.h"
#include "Support/GameDiscs.h"
#include "Support/MenuAchievements.h"
#include "Support/MenuWords.h"
#include "Support/OptionsRows.h"
#include "Support/MenuOracleRun.h"
#include "Support/PressedKeys.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <vector>

using namespace Weltall;

// The options screen (the port's) as a menu opened from a disc opens it: from the title's first orb and the Normal
// Menu's eighth, its changes handed on as they are made and kept as it closes.
namespace
{
	class FRecordedSettings final : public IMenuSettings
	{
	public:
		const FPlayerSettings& Settings() const override { return Current; }
		void Change(const FPlayerSettings& Settings) override
		{
			Current = Settings;
			++Changes;
		}
		void Keep() override { Kept.push_back(Current); }
		FDisplayModes DisplayModes() const override { return Display; }
		IMenuAssets* Assets() const override { return AssetExport; }
		IMenuDeviceFiles* DeviceFiles() const override { return Files; }
		IMenuUpdates* Updates() const override { return Newest; }
		IMenuAchievements* Achievements() const override { return Unlocks; }
		FMenuMods Mods() const override { return Found; }
		FSoundSources SoundSources() const override { return Sources; }
		bool HasExampleScenes() const override { return bExampleScenes; }
		EExampleScenesCopy CopyExampleScenes(bool bReplace) override
		{
			Copies.push_back(bReplace);
			return bReplace ? EExampleScenesCopy::Copied : EExampleScenesCopy::AlreadyThere;
		}

		FPlayerSettings Current;
		FDisplayModes Display;
		int32 Changes = 0;
		std::vector<FPlayerSettings> Kept;
		IMenuAssets* AssetExport = nullptr;
		IMenuDeviceFiles* Files = nullptr;
		IMenuUpdates* Newest = nullptr;
		IMenuAchievements* Unlocks = nullptr;
		FMenuMods Found;
		FSoundSources Sources;
		bool bExampleScenes = false;
		/** Each copy of the example scenes asked for: whether it replaced the one there, which it finds there always. */
		std::vector<bool> Copies;
	};

	FPadState Holding(EPadButton Button)
	{
		return {FPadState::Bit(Button)};
	}

	bool Drawn(const TResult<bool>& Frame)
	{
		if (!Frame)
		{
			FAIL(Frame.Error().Message);
		}
		return *Frame;
	}

	/** A button pressed for a frame and let go for a few, the menu running on. */
	void Press(FMenuPlay& Menu, EPadButton Button, int32 Frames = 8)
	{
		REQUIRE(Drawn(Menu.Frame(Holding(Button))));
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			REQUIRE(Drawn(Menu.Frame({})));
		}
	}

	void PastBalance(FMenuPlay& Menu, int32 Further = 0)
	{
		for (int32 Row = 0; Row < FSettingsPages::RowCount(ESettingsPage::Modding) - 1 + Further; ++Row)
		{
			Press(Menu, EPadButton::Down);
		}
	}

	void Wait(FMenuPlay& Menu, int32 Frames)
	{
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			REQUIRE(Drawn(Menu.Frame({})));
		}
	}
}

TEST_CASE("The Assets page changes replacements and starts, refreshes and cancels an export", "[Menu][Content][Assets]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	class FExporter final : public IMenuAssets
	{
	public:
		FMenuAssetProgress Progress() const override { return Current; }
		bool StartExport(EAssetExportKind Kind) override
		{
			++Starts;
			Started = Kind;
			Current = {EAssetExportState::Running, Kind, 0, 100, Current.Revision + 1};
			return true;
		}
		EShareableStart StartShareable(std::string_view, bool) override { return EShareableStart::Started; }
		void CancelExport() override { ++Cancels; Current.State = EAssetExportState::Cancelled; ++Current.Revision; }
		FMenuAssetProgress Current;
		EAssetExportKind Started = EAssetExportKind::Dump;
		int32 Starts = 0;
		int32 Cancels = 0;
	} Exporter;
	FRecordedSettings Settings;
	Settings.AssetExport = &Exporter;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 from Display turns to the last page, Modding; past its balance rows and the mods' heading to Assets, opened.
	Press(Menu, EPadButton::L1);
	PastBalance(Menu);
	Press(Menu, EPadButton::Cross);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.bExternalAssets);
	CHECK(Settings.Current.Balance == FGameBalance{});
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.bCaptureTextures);
	// The packs' kinds of picture: Confirm on the first hides a pack's text.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	CHECK_FALSE(Settings.Current.PackKinds.bText);
	CHECK(Settings.Current.PackKinds.bPortraits);
	for (int32 Row = 0; Row < AssetRow::PackKinds; ++Row)
	{
		Press(Menu, EPadButton::Down);
	}
	Press(Menu, EPadButton::Cross);
	CHECK(Exporter.Starts == 1);
	CHECK(Exporter.Started == EAssetExportKind::Textures);
	Exporter.Current.Completed = 75;
	++Exporter.Current.Revision;
	Wait(Menu, 4);
	Press(Menu, EPadButton::Cross);
	CHECK(Exporter.Cancels == 1);
	// Circle back to Modding's Assets row, where Right changes nothing, and again to close.
	Press(Menu, EPadButton::Circle);
	CHECK(Settings.Kept.empty());
	const int32 Changes = Settings.Changes;
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Changes == Changes);
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().bExternalAssets);
}

TEST_CASE("The Modding page changes balance and party options without external assets", "[Menu][Content][Balance]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 from Display: Modding, the cursor on Experience under the Balance heading; Right twice makes it 2x.
	Press(Menu, EPadButton::L1);
	Press(Menu, EPadButton::Right);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Balance.Experience == ERewardRate::Double);
	// Down to Gold, Left: three quarters; Down to Encounters, Left: half as many.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Balance.Gold == ERewardRate::ThreeQuarters);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Balance.Encounters == EEncounterRate::Half);
	// Down turns Deathblow levels off; once more, Left wraps Deathblow practice round to None, then Battle rules to
	// Rebalanced; past Arena rules, Left turns the damage cap off, story mode on, then the party-change switch on; Up seven
	// times returns to Encounters, which Left steps again.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK_FALSE(Settings.Current.Balance.bDeathblowLevels);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Balance.DeathblowPractice == EDeathblowPractice::None);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Balance.BattleRules == EBattleRules::Rebalanced);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK_FALSE(Settings.Current.Balance.bDamageCap);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Balance.bStoryMode);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.bPartyChangeAnywhere);
	for (int32 Row = 0; Row < 7; ++Row)
	{
		Press(Menu, EPadButton::Up);
	}
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Balance.Encounters == EEncounterRate::Quarter);
	// Confirm does nothing on a balance row; R1 turns on round to Display.
	Press(Menu, EPadButton::Cross);
	Press(Menu, EPadButton::R1);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Balance == FGameBalance{ERewardRate::Double, ERewardRate::ThreeQuarters, EEncounterRate::Quarter, false, false, EDeathblowPractice::None, EBattleRules::Rebalanced, EArenaRules::Original, false, true});
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().Balance.Gold == ERewardRate::ThreeQuarters);
}

TEST_CASE("A mod found has a row on the Modding page that switches it and opens its page", "[Menu][Content][Mods]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	Settings.Found = {true, "0.11.4", {}};
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 to Modding; past the balance rows and the mods' heading to Perfect Works, which Right switches on.
	Press(Menu, EPadButton::L1);
	PastBalance(Menu);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.PerfectWorks.bEnabled);
	CHECK(Settings.Current.Balance == FGameBalance{});
	// Cross opens its page on its switch; Down past the Story heading to Script, which Left sets to the original's.
	Press(Menu, EPadButton::Cross);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK_FALSE(Settings.Current.PerfectWorks.bScript);
	// Circle back to the mod's row, where Right switches it off; again to close.
	Press(Menu, EPadButton::Circle);
	Press(Menu, EPadButton::Right);
	CHECK_FALSE(Settings.Current.PerfectWorks.bEnabled);
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK_FALSE(Settings.Kept.front().PerfectWorks.bScript);
}

TEST_CASE("The Italian translation's patch found has a row on the Modding page that switches it and opens its page", "[Menu][Content][Mods]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	Settings.Found.bItalian = true;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 to Modding; past the balance rows and the mods' heading to the translation's row, which Right switches on.
	Press(Menu, EPadButton::L1);
	PastBalance(Menu);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Italian.bEnabled);
	CHECK_FALSE(Settings.Current.PerfectWorks.bEnabled);
	// Cross opens its page on its switch; Down twice to the commands, which Right sets to the Japanese.
	Press(Menu, EPadButton::Cross);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Italian.bJapaneseCommands);
	CHECK_FALSE(Settings.Current.Italian.bJapaneseVoices);
	Press(Menu, EPadButton::Circle);
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().Italian.bJapaneseCommands);
}

TEST_CASE("The Modding page's Disc 2 rows switch the expansions, choose the one offered and copy the example scenes, a second Confirm replacing a copy", "[Menu][Content][Mods]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	Settings.bExampleScenes = true;
	Settings.Found.Expansions = {{"Abel", {"Abel's tale", "A. Writer", "1.0"}, true, false, 0}, {"Broken", {"Broken", "", ""}, false, false, 0},
		{"Zeboim", {"Zeboim", "", ""}, true, false, 2}};
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 to Modding; past the balance rows and the second disc's heading to its expansions, which Right switches off.
	Press(Menu, EPadButton::L1);
	PastBalance(Menu);
	Press(Menu, EPadButton::Right);
	CHECK_FALSE(Settings.Current.Expansions.bEnabled);
	// Off, the rows of the expansions found are gone: Down is the example scenes' row, whose Confirm finds them there.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	CHECK(Settings.Copies == std::vector<bool>{false});
	// Away and back, the row asks again; Confirm on the switch turns it on.
	Press(Menu, EPadButton::Up);
	Press(Menu, EPadButton::Cross);
	CHECK(Settings.Current.Expansions.bEnabled);
	// The expansion offered, the first that plays: Right the next that plays, past the broken one, Right round to the
	// first, Left back.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Expansions.Folder == "Zeboim");
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Expansions.Folder == "Abel");
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Expansions.Folder == "Zeboim");
	// The broken one's row changes nothing, nor the row of the one with files for another disc; then the example
	// scenes: there already, a second Confirm replaces them.
	for (int32 Row = 0; Row < 2; ++Row)
	{
		Press(Menu, EPadButton::Down);
		Press(Menu, EPadButton::Right);
		Press(Menu, EPadButton::Cross);
		CHECK(Settings.Current.Expansions.Folder == "Zeboim");
	}
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	Press(Menu, EPadButton::Cross);
	CHECK(Settings.Copies == std::vector<bool>{false, false, true});
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().Expansions == FExpansionOptions{true, "Zeboim"});
}

TEST_CASE("Everything the Modding page's Disc 2 rows tell is in the game's font and fits", "[Menu][Content][Mods]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	Testing::InEachMenuLanguage([&](const FMesFont& Font)
	{
		namespace Text = OptionsText::Modding;
		// Names with the font's widest letters, as long as the rows show them: a value's 16 letters, a line's 30.
		const std::string Value = std::string(14, 'W') + "..";
		const std::string Line = std::string(28, 'W') + "..";
		std::vector<FSettingsRow> Rows;
		Rows.push_back({std::string(Text::Disc2), {}, {}});
		for (const OptionsText::FWords Switch : {OptionsText::On, OptionsText::Off})
		{
			Rows.push_back({std::string(Text::Expansions.Label), std::string(Switch), OptionsText::Fill(Text::Expansions.Help)});
		}
		Rows.push_back({std::string(Text::Expansion), Value, OptionsText::Fill(Text::ExpansionHelp, {Line, Line})});
		Rows.push_back({Value, std::string(Text::Unplayable), OptionsText::Fill(Text::UnplayableHelp, {Line})});
		Rows.push_back({Value, std::string(Text::Unchanged), OptionsText::Fill(Text::UnchangedHelp, {Line})});
		for (const std::string& Files : {std::string(OptionsText::Saves::OneFile), OptionsText::Counted(OptionsText::Saves::OneFile, OptionsText::Saves::ManyFiles, 999)})
		{
			Rows.push_back({Value, std::string(Text::ForAnotherDisc), OptionsText::Fill(Text::ForAnotherDiscHelp, {Line, Files})});
		}
		for (const auto& Help : {Text::ExampleScenes.Help, Text::ExampleScenesCopied, Text::ExampleScenesThere, Text::ExampleScenesFailed})
		{
			Rows.push_back({std::string(Text::ExampleScenes.Label), {}, OptionsText::Fill(Help)});
		}
		for (const auto& Help : {Text::ExportDisc2.Help, Text::ExportDisc2Working, Text::ExportDisc2Done, Text::ExportDisc2Failed, Text::ExportDisc2Unavailable})
		{
			for (const OptionsText::FWords Shown : {OptionsText::FWords("100%"), OptionsText::Assets::States[1], OptionsText::Assets::States[3], OptionsText::Assets::States[5]})
			{
				Rows.push_back({std::string(Text::ExportDisc2.Label), std::string(Shown), OptionsText::Fill(Help)});
			}
		}
		for (const auto& Help : {Text::MakeShareable.Help, Text::MakeShareableWorking, Text::MakeShareableDone, Text::MakeShareableFailed, Text::MakeShareableUnavailable,
			Text::MakeShareableThere})
		{
			for (const OptionsText::FWords Shown : {OptionsText::FWords("100%"), OptionsText::Assets::States[1], OptionsText::Assets::States[3], OptionsText::Assets::States[5]})
			{
				Rows.push_back({std::string(Text::MakeShareable.Label), std::string(Shown), OptionsText::Fill(Help, {Line})});
			}
		}
		Testing::CheckOptionsRowsFit(Rows, Font);
	});
}

TEST_CASE("The Modding page's Export Disc 2 row starts the export and stops it, and waits while another export runs", "[Menu][Content][Mods]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	class FExporter final : public IMenuAssets
	{
	public:
		FMenuAssetProgress Progress() const override { return Current; }
		bool StartExport(EAssetExportKind Kind) override
		{
			Started.push_back(Kind);
			Current = {EAssetExportState::Running, Kind, 0, 935, Current.Revision + 1};
			return true;
		}
		EShareableStart StartShareable(std::string_view Folder, bool bReplace) override
		{
			Shared.emplace_back(Folder, bReplace);
			if (bCopyThere && !bReplace)
			{
				return EShareableStart::CopyThere;
			}
			Current = {EAssetExportState::Running, EAssetExportKind::Shareable, 0, 12, Current.Revision + 1};
			return EShareableStart::Started;
		}
		void CancelExport() override { ++Cancels; Current.State = EAssetExportState::Cancelled; ++Current.Revision; }
		FMenuAssetProgress Current;
		std::vector<EAssetExportKind> Started;
		std::vector<std::pair<std::string, bool>> Shared;
		bool bCopyThere = false;
		int32 Cancels = 0;
	} Exporter;
	FRecordedSettings Settings;
	Settings.AssetExport = &Exporter;
	// An export left as written: found, and told as unchanged rather than playable.
	Settings.Found.Expansions = {{"Disc 2 (export)", {"Disc 2 (export)", "", ""}, false, true, 0}};
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 to Modding; past the balance rows, Assets, the expansions' switch and the unchanged export's row to Export Disc 2.
	Press(Menu, EPadButton::L1);
	PastBalance(Menu, 3);
	Press(Menu, EPadButton::Cross);
	CHECK(Exporter.Started == std::vector<EAssetExportKind>{EAssetExportKind::Disc2});
	// Its progress followed while the screen is open; Confirm again stops it after its step.
	Exporter.Current.Completed = 400;
	++Exporter.Current.Revision;
	Wait(Menu, 4);
	Press(Menu, EPadButton::Cross);
	CHECK(Exporter.Cancels == 1);
	// Another export running, the row waits: Confirm neither starts this one nor stops that one.
	Exporter.Current = {EAssetExportState::Running, EAssetExportKind::Textures, 10, 100, Exporter.Current.Revision + 1};
	Wait(Menu, 4);
	Press(Menu, EPadButton::Cross);
	CHECK(Exporter.Started.size() == 1);
	CHECK(Exporter.Cancels == 1);
	// The unchanged export's row above changes nothing.
	Press(Menu, EPadButton::Up);
	Press(Menu, EPadButton::Cross);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Expansions == FExpansionOptions{});
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
}

TEST_CASE("The Modding page's Make shareable row copies the offered expansion, asks before replacing its copy, and stops", "[Menu][Content][Mods]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	class FExporter final : public IMenuAssets
	{
	public:
		FMenuAssetProgress Progress() const override { return Current; }
		bool StartExport(EAssetExportKind Kind) override
		{
			Started.push_back(Kind);
			Current = {EAssetExportState::Running, Kind, 0, 935, Current.Revision + 1};
			return true;
		}
		EShareableStart StartShareable(std::string_view Folder, bool bReplace) override
		{
			Shared.emplace_back(Folder, bReplace);
			if (!bReplace)
			{
				return EShareableStart::CopyThere;
			}
			Current = {EAssetExportState::Running, EAssetExportKind::Shareable, 0, 12, Current.Revision + 1};
			return EShareableStart::Started;
		}
		void CancelExport() override { ++Cancels; Current.State = EAssetExportState::Cancelled; ++Current.Revision; }
		FMenuAssetProgress Current;
		std::vector<EAssetExportKind> Started;
		std::vector<std::pair<std::string, bool>> Shared;
		int32 Cancels = 0;
	} Exporter;
	FRecordedSettings Settings;
	Settings.AssetExport = &Exporter;
	Settings.Found.Expansions = {{"My Disc 2", {"My Disc 2", "A tester", "1.0"}, true, false, 0}};
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 to Modding; past the balance rows, Assets, the expansions' switch, the expansion and Export Disc 2.
	Press(Menu, EPadButton::L1);
	PastBalance(Menu, 4);
	// Its copy there already: nothing starts until a second Confirm, which replaces it.
	Press(Menu, EPadButton::Cross);
	Press(Menu, EPadButton::Cross);
	using FShared = std::vector<std::pair<std::string, bool>>;
	CHECK(Exporter.Shared == FShared{{"My Disc 2", false}, {"My Disc 2", true}});
	CHECK(Exporter.Started.empty());
	// Its progress followed while the screen is open; Confirm again stops it after its step.
	Exporter.Current.Completed = 6;
	++Exporter.Current.Revision;
	Wait(Menu, 4);
	Press(Menu, EPadButton::Cross);
	CHECK(Exporter.Cancels == 1);
	// The cursor gone and back, the copy is asked about anew.
	Press(Menu, EPadButton::Up);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	CHECK(Exporter.Shared.size() == 3);
	CHECK(Exporter.Shared.back() == std::pair<std::string, bool>{"My Disc 2", false});
	// Another export running, the row waits: Confirm neither starts this one nor stops that one.
	Exporter.Current = {EAssetExportState::Running, EAssetExportKind::Textures, 10, 100, Exporter.Current.Revision + 1};
	Wait(Menu, 4);
	Press(Menu, EPadButton::Cross);
	CHECK(Exporter.Shared.size() == 3);
	CHECK(Exporter.Cancels == 1);
	Press(Menu, EPadButton::Circle, 40);
}

TEST_CASE("On a device, the Modding page has External assets in the Assets row's place, then the device's mods, the cursor kept as rows come above", "[Menu][Content][Mods]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	class FNoExports final : public IMenuAssets
	{
	public:
		FMenuAssetProgress Progress() const override { return {}; }
		bool StartExport(EAssetExportKind) override { return false; }
		EShareableStart StartShareable(std::string_view, bool) override { return EShareableStart::Started; }
		void CancelExport() override {}
	} Exports;
	class FDevice final : public IMenuDeviceFiles
	{
	public:
		FTransferStatus Shown;
		std::vector<EDeviceTransfer> Started;
		std::vector<std::filesystem::path> Removed;
		FTransferStatus Status() const override { return Shown; }
		bool Start(EDeviceTransfer Kind, const std::filesystem::path& = {}) override
		{
			Started.push_back(Kind);
			Shown.Kind = Kind;
			Shown.State = ETransferState::Picking;
			++Shown.Revision;
			return true;
		}
		std::vector<FModItem> Mods() const override
		{
			FModItem Pack;
			Pack.Kind = EModItemKind::Textures;
			Pack.Path = "Assets/textures/HD";
			Pack.Name = "HD";
			return {Pack};
		}
		EModRemoval RemoveMod(const std::filesystem::path& Path) override
		{
			Removed.push_back(Path);
			return EModRemoval::Removed;
		}
	} Device;
	FRecordedSettings Settings;
	Settings.AssetExport = &Exports;
	Settings.Files = &Device;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 to Modding; past the balance rows and the mods' heading to External assets, which Right and Confirm switch.
	Press(Menu, EPadButton::L1);
	PastBalance(Menu);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.bExternalAssets);
	Press(Menu, EPadButton::Cross);
	CHECK_FALSE(Settings.Current.bExternalAssets);
	// Down past the device's heading to Add from a zip.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	CHECK(Device.Started == std::vector<EDeviceTransfer>{EDeviceTransfer::ModZip});
	// Perfect Works added: its row comes above, the cursor stays on Add from a zip.
	Device.Shown.State = ETransferState::Done;
	Device.Shown.Added = FAddedMod{EAddedContent::PerfectWorks, "0.11.4", 4428, false};
	++Device.Shown.Revision;
	Settings.Found = {true, "0.11.4", {}};
	Wait(Menu, 4);
	Press(Menu, EPadButton::Cross);
	CHECK(Device.Started == std::vector<EDeviceTransfer>{EDeviceTransfer::ModZip, EDeviceTransfer::ModZip});
	// Added to be used: Perfect Works switched on (from the next start).
	CHECK(Settings.Current.PerfectWorks.bEnabled);
	CHECK_FALSE(Settings.Current.bExternalAssets);
	// Down to Add a folder, then the pack, removed on a second Confirm.
	Device.Shown.State = ETransferState::Cancelled;
	++Device.Shown.Revision;
	Wait(Menu, 4);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	CHECK(Device.Started.back() == EDeviceTransfer::ModFolder);
	// A texture pack added: External assets switched on at once.
	Device.Shown.State = ETransferState::Done;
	Device.Shown.Added = FAddedMod{EAddedContent::Textures, "HD", 600, false};
	++Device.Shown.Revision;
	Wait(Menu, 4);
	CHECK(Settings.Current.bExternalAssets);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	CHECK(Device.Removed.empty());
	Press(Menu, EPadButton::Cross);
	CHECK(Device.Removed == std::vector<std::filesystem::path>{"Assets/textures/HD"});
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().PerfectWorks.bEnabled);
	CHECK(Settings.Kept.front().bExternalAssets);
}

TEST_CASE("The title's first orb opens the options screen, whose changes are made at once and kept as it closes", "[Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	// Down from Continue to the first orb, and Cross (the US discs' Confirm): the layer flies in.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// It opens on Display; R1 turns to Sound, on its first volume past the heading, which Left lowers. Down past the
	// other volumes and the next heading to the output, which Right sets to Wide-Stereo.
	Press(Menu, EPadButton::R1);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Volumes.Master == 90);
	for (int32 Row = 0; Row < 5; ++Row)
	{
		Press(Menu, EPadButton::Down);
	}
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.SoundOutput == ESoundOutput::WideStereo);
	CHECK(Settings.Changes == 2);
	// L1 turns back to Display, round to Modding and on to Fixes; Right picks Original.
	Press(Menu, EPadButton::L1);
	Press(Menu, EPadButton::L1);
	Press(Menu, EPadButton::L1);
	Press(Menu, EPadButton::Right);
	CHECK_FALSE(Settings.Current.Fixes.Field.bRecoverPartyHpGivesHp);
	CHECK_FALSE(Settings.Current.Fixes.BattleRules.bDefUpOnFoot);
	// Right again: Custom, and Cross opens the fixes' list on the first fix; Left turns it back on.
	Press(Menu, EPadButton::Right);
	Press(Menu, EPadButton::Cross);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Fixes.Field.bRecoverPartyHpGivesHp);
	CHECK_FALSE(Settings.Current.Fixes.Field.bZeroFrameFadeSnaps);
	CHECK(Settings.Kept.empty());
	// Circle back to Fixes, and again to close: the settings are kept once, the title's arc back.
	Press(Menu, EPadButton::Circle);
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().SoundOutput == ESoundOutput::WideStereo);
	CHECK(Settings.Kept.front().Volumes.Master == 90);
	CHECK(Settings.Kept.front().Fixes.Field.bRecoverPartyHpGivesHp);
	CHECK_FALSE(Menu.Menu().HasEnded());
	// The title goes on: Up twice to New Game, which ends it.
	Press(Menu, EPadButton::Up);
	Press(Menu, EPadButton::Up);
	REQUIRE(Drawn(Menu.Frame(Holding(EPadButton::Cross))));
	bool bEnded = false;
	for (int32 Frame = 0; Frame < 200 && !bEnded; ++Frame)
	{
		bEnded = !Drawn(Menu.Frame({}));
	}
	CHECK(bEnded);
}

TEST_CASE("Discs that give voices while the options screen is open change the Sound page's choices at once", "[Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	Settings.Sources.bEnglish = true;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// Sound, down from the first volume past the others, the output's rows, the heading and the menus' language to the
	// voices: English alone, which Right does not change.
	Press(Menu, EPadButton::R1);
	for (int32 Row = 0; Row < 8; ++Row)
	{
		Press(Menu, EPadButton::Down);
	}
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.VoiceLanguage == EVoiceLanguage::Automatic);
	CHECK(Settings.Changes == 0);
	// The undub's discs added meanwhile (the host looked for voices again): Japanese is there to pick.
	Settings.Sources.bUndub = true;
	Wait(Menu, 4);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.VoiceLanguage != EVoiceLanguage::Automatic);
	CHECK(Settings.Changes == 1);
}

TEST_CASE("The Display page's updates row asks for the newest release, and opens its page once a newer one is known", "[Menu][Content][Updates]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	class FNewest final : public IMenuUpdates
	{
	public:
		FUpdateNews News() override { return Known; }
		bool Check() override
		{
			++Checks;
			Known = {EUpdateState::Asking};
			return true;
		}
		bool OpenPage() override
		{
			++Opened;
			return true;
		}
		FUpdateNews Known;
		int32 Checks = 0;
		int32 Opened = 0;
	} Newest;
	FRecordedSettings Settings;
	Settings.Newest = &Newest;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// Display, down to its last row, the check at startup, which Left turns off; up to the check itself.
	FSettingsContext Rows;
	Rows.Updates.emplace();
	for (int32 Row = 1; Row < FSettingsPages::RowCount(ESettingsPage::Display, Rows); ++Row)
	{
		Press(Menu, EPadButton::Down);
	}
	Press(Menu, EPadButton::Left);
	CHECK_FALSE(Settings.Current.bCheckForUpdates);
	Press(Menu, EPadButton::Up);
	const int32 Changes = Settings.Changes;
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Changes == Changes);
	Press(Menu, EPadButton::Cross);
	CHECK(Newest.Checks == 1);
	CHECK(Newest.Opened == 0);
	// The answer comes while the page is open: Cross opens the newer version's page, and asks no more.
	Newest.Known = {EUpdateState::Newer, "1.0.6"};
	Wait(Menu, 4);
	Press(Menu, EPadButton::Cross);
	CHECK(Newest.Checks == 1);
	CHECK(Newest.Opened == 1);
	// The screen opened again has it first.
	Press(Menu, EPadButton::Circle, 40);
	Press(Menu, EPadButton::Cross, 40);
	Press(Menu, EPadButton::Cross);
	CHECK(Newest.Checks == 1);
	CHECK(Newest.Opened == 2);
}

TEST_CASE("The achievements' page signs in with what is typed, and shows a list with its pictures", "[Menu][Content][Achievements]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	Testing::FMenuAchievements Unlocks;
	FRecordedSettings Settings;
	Settings.Unlocks = &Unlocks;
	Testing::FPressedKeys Keys;
	FPlayerTyping Typing;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings, &Keys, nullptr, false, &Typing);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 from Display to Modding, and to the page before it, whose first row is the name.
	Press(Menu, EPadButton::L1);
	Press(Menu, EPadButton::L1);
	CHECK_FALSE(Typing.IsAsked());
	Press(Menu, EPadButton::Cross);
	REQUIRE(Typing.IsAsked());
	CHECK(Keys.bListening);
	Typing.Add("Fei");
	Wait(Menu, 2);
	// The game's buttons are the keyboard's while it types: Down does not leave the row.
	Press(Menu, EPadButton::Down);
	REQUIRE(Typing.IsAsked());
	CHECK(Typing.Text() == "Fei");
	Keys.Press("Enter");
	Wait(Menu, 2);
	REQUIRE(Typing.IsAsked());
	CHECK(Typing.IsSecret());
	Typing.Add("Slam");
	Wait(Menu, 1);
	Keys.Press("Enter");
	Wait(Menu, 2);
	CHECK_FALSE(Typing.IsAsked());
	CHECK_FALSE(Keys.bListening);
	CHECK(Unlocks.SignedInWith == std::pair<std::string, std::string>("Fei", "Slam"));

	Unlocks.Now = {EAchievementsState::Ready, ESignInProblem::None, "Fei", 1, 3};
	Wait(Menu, 4);
	// Its first row opens the list, on the first achievement under the heading, whose picture has not come yet.
	const auto PictureTexel = [&Menu] { return Menu.Menu().Vram().ConsoleUnits()[0]; };
	const uint16 Before = PictureTexel();
	Press(Menu, EPadButton::Cross);
	CHECK(PictureTexel() == Before);
	Unlocks.Pictures["2"] = Testing::FMenuAchievements::Colored(0xFF, 0xFF, 0xFF);
	Unlocks.Pictures["1"] = Testing::FMenuAchievements::Colored(0xFF, 0, 0);
	Wait(Menu, 2);
	// One still to unlock is grey, and darker.
	CHECK(PictureTexel() == 0xBDEF);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Down);
	CHECK(PictureTexel() == 0x801F);
	Press(Menu, EPadButton::Circle);
	// Back on the page; the sound's row, which Left turns off.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK_FALSE(Settings.Current.bAchievementSound);
	CHECK(Settings.Current.bAchievementMessages);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	CHECK(Unlocks.SignOuts == 0);
	Press(Menu, EPadButton::Cross);
	CHECK(Unlocks.SignOuts == 1);
}

TEST_CASE("The CRT filter's row opens its parts, each change handed on at once, and Cancel goes back to the row", "[Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// Display without the window's rows: down six to the CRT filter, and Right: the monitor's look.
	for (int32 Row = 0; Row < 6; ++Row)
	{
		Press(Menu, EPadButton::Down);
	}
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Display.Crt == ECrtFilter::Monitor);
	// Cross opens its parts; down seven to Curvature, and Right: the monitor's look a step bulging, the player's own,
	// handed on as it is made.
	Press(Menu, EPadButton::Cross);
	for (int32 Row = 0; Row < 7; ++Row)
	{
		Press(Menu, EPadButton::Down);
	}
	const int32 Before = Settings.Changes;
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Changes == Before + 1);
	CHECK(Settings.Current.Display.Crt == ECrtFilter::Custom);
	FCrtLook Bulging = FCrtLook::Monitor();
	Bulging.Curvature = 1;
	CHECK(Settings.Current.Display.CustomCrt == Bulging);
	// Circle goes back to the CRT filter's row: Right steps it on from Custom, round to off.
	Press(Menu, EPadButton::Circle);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Display.Crt == ECrtFilter::Off);
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().Display.CustomCrt == Bulging);
}

TEST_CASE("The Normal Menu's eighth orb, over Status, opens the options screen and is not remembered", "[Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	Settings.Display = {{{1280, 720}, {1920, 1080}}, {1280, 720}, true};
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::Normal, 0, true}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 60);
	// A new game's menu opens on Status; Up is the eighth orb.
	Press(Menu, EPadButton::Up);
	Press(Menu, EPadButton::Cross, 40);
	// It opens on Display, on full screen; Down to the window's size, Right: the display's next size up from the window's;
	// Down twice, past the mouse in a window, Left: the picture 4:3; Down three times, past integer scaling, to the
	// scenery's texels, Right: crisp.
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Display.WindowSize == FDisplaySize{1920, 1080});
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Left);
	CHECK(Settings.Current.Display.Aspect == EDisplayAspect::Standard);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Right);
	CHECK(Settings.Current.Field.Filter == EFieldTextureFilter::Crisp);
	// R1 past Sound to Camera, Down twice and Right: the view no longer steps aside for scenes; then the reset puts it back.
	Press(Menu, EPadButton::R1);
	Press(Menu, EPadButton::R1);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Right);
	CHECK_FALSE(Settings.Current.Camera.bYieldsToScenes);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Right);
	CHECK_FALSE(Settings.Current.Camera.bSteadyFollow);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	CHECK(Settings.Current.Camera == FFieldCameraOffsets::Defaults());
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().Field.Filter == EFieldTextureFilter::Crisp);
	CHECK(Settings.Kept.front().Display == FDisplayOptions{{1920, 1080}, EDisplayAspect::Standard});
	// The menu closes on the eighth orb; a save keeps the command the original's arc has.
	REQUIRE(Drawn(Menu.Frame(Holding(EPadButton::Circle))));
	bool bEnded = false;
	for (int32 Frame = 0; Frame < 200 && !bEnded; ++Frame)
	{
		bEnded = !Drawn(Menu.Frame({}));
	}
	CHECK(bEnded);
	CHECK(Menu.Game().MenuLastCommand == 6);
}

TEST_CASE("The options screen's Controls page binds the key the player presses, at once, its keys drawn as their pictures", "[Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRecordedSettings Settings;
	Testing::FPressedKeys Keys;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings, &Keys);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	Wait(Menu, 30);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross, 40);
	// L1 from Display turns past the last page, Modding, to Controls: the device, a heading and five buttons' two keys each, the cursor on
	// Up; on to Cross.
	Press(Menu, EPadButton::L1);
	Press(Menu, EPadButton::L1);
	const auto ShownKeys = [&Menu]() { return Menu.Menu().Snapshot().Keys; };
	REQUIRE(ShownKeys().size() == 10);
	CHECK(ShownKeys()[0] == FButtonGlyph{EButtonIconSet::Keyboard, "W", "W"});
	const std::vector<FMenuPrimitive>& Primitives = Menu.Menu().Snapshot().Primitives;
	CHECK(std::count_if(Primitives.begin(), Primitives.end(), [](const FMenuPrimitive& Primitive) { return Primitive.ButtonRole >= MenuKeyRole; }) == 10);
	// The player touches a controller: its buttons are shown; back on the keyboard, its keys.
	Keys.Family = EInputFamily::Gamepad;
	Wait(Menu, 2);
	CHECK(ShownKeys()[0] == FButtonGlyph{EButtonIconSet::Xbox, "Gamepad_DPad_Up", "DPad_Up"});
	Keys.Family = EInputFamily::KeyboardAndMouse;
	Wait(Menu, 2);
	CHECK(ShownKeys()[0].Key == "W");
	for (int32 Row = 0; Row < 4; ++Row)
	{
		Press(Menu, EPadButton::Down);
	}
	// Confirm listens: the pad's buttons do nothing until a key is heard (Circle would close the screen).
	Press(Menu, EPadButton::Cross);
	CHECK(Keys.bListening);
	Press(Menu, EPadButton::Circle);
	CHECK(Keys.bListening);
	Keys.Press("Q");
	Wait(Menu, 4);
	CHECK_FALSE(Keys.bListening);
	CHECK(Settings.Current.Controls.KeyAt(EControlAction::Cross, EInputFamily::KeyboardAndMouse, 0) == "Q");
	CHECK(Settings.Current.Controls.KeyAt(EControlAction::Circle, EInputFamily::KeyboardAndMouse, 0) == "E");
	CHECK(Settings.Kept.empty());
	// Triangle (the menus' Square) takes Enter off Cross's second place, then cannot take off its only key.
	Press(Menu, EPadButton::Right);
	Press(Menu, EPadButton::Triangle);
	CHECK(Settings.Current.Controls.KeyAt(EControlAction::Cross, EInputFamily::KeyboardAndMouse, 1).empty());
	const FControlBindings Bound = Settings.Current.Controls;
	Press(Menu, EPadButton::Left);
	Press(Menu, EPadButton::Triangle);
	CHECK(Settings.Current.Controls == Bound);
	// Down to Circle, its second place: a key there in Escape's.
	Press(Menu, EPadButton::Right);
	Press(Menu, EPadButton::Down);
	Press(Menu, EPadButton::Cross);
	Keys.Press("O");
	Wait(Menu, 4);
	CHECK(Settings.Current.Controls.KeyAt(EControlAction::Circle, EInputFamily::KeyboardAndMouse, 1) == "O");
	CHECK(std::find(ShownKeys().begin(), ShownKeys().end(), FButtonGlyph{EButtonIconSet::Keyboard, "O", "O"}) != ShownKeys().end());
	// Square (the menus' Triangle) swaps the row's two keys; Triangle then clears the second, E.
	Press(Menu, EPadButton::Square);
	CHECK(Settings.Current.Controls.KeyAt(EControlAction::Circle, EInputFamily::KeyboardAndMouse, 0) == "O");
	Press(Menu, EPadButton::Triangle);
	CHECK(Settings.Current.Controls.KeyAt(EControlAction::Circle, EInputFamily::KeyboardAndMouse, 1).empty());
	// Circle closes the screen and keeps the bindings.
	Press(Menu, EPadButton::Circle, 40);
	REQUIRE(Settings.Kept.size() == 1);
	CHECK(Settings.Kept.front().Controls.KeyAt(EControlAction::Cross, EInputFamily::KeyboardAndMouse, 0) == "Q");
	CHECK(Keys.Listens == 2);
}


TEST_CASE("Saving and loading show the card gauge for the time chosen and play its three effects once", "[Menu][Content]")
{
	using namespace Testing;
	using namespace MenuPad;
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const bool bLoad = GENERATE(false, true);
	const ECardAnimation Animation = GENERATE(ECardAnimation::Original, ECardAnimation::TwoSeconds);
	FRecordedSettings Settings;
	Settings.Current.CardAnimation = Animation;
	FMenuScenario Scenario{bLoad ? "card_animation_load" : "card_animation_save", bLoad ? EMenuMode::LoadGame : EMenuMode::Normal, 1,
		{{0, 50}, {Cross, 2}, {0, 110}, {Cross, 2}, {0, 40}, {Cross, 2}, {0, 30}, {Left, 2}, {0, 6}, {Cross, 2}, {0, 300}, {Cross, 2}, {0, 60}}, 660};
	Scenario.Cards = {{{MenuCardSaves::FirstSave()}, {}}};
	std::vector<int32> Widths;
	std::vector<uint8> Effects;
	int32 DoneSounds = 0;
	bool bComplete = false;
	RunMenuScenario(*Disc, Scenario, &Settings, [&](const FMenuFrame& Frame, const std::vector<uint8>& Mixed, const std::vector<uint8>& SystemSounds)
		{
			Effects.insert(Effects.end(), Mixed.begin(), Mixed.end());
			DoneSounds += static_cast<int32>(std::count(SystemSounds.begin(), SystemSounds.end(), 0x34));
			for (const FMenuPrimitive& Piece : Frame.Primitives)
			{
				if (Piece.Code != MenuGpu::FlatQuad || Piece.Corners[0].X != 32 || Piece.Corners[0].Y != 97)
				{
					continue;
				}
				const int32 Width = Piece.Corners[1].X - 32;
				if (Piece.Corners[0].Color == FDrawColor{160, 160, 0})
				{
					Widths.push_back(Width);
				}
				bComplete |= Width == 256 && Piece.Corners[0].Color == FDrawColor{0, 160, 0};
			}
		});
	// Each piece's width for its frames, in order; a save's message then closes over the next width for a frame.
	const FCardAccessTiming Timing = CardAccessTiming(Animation, bLoad);
	std::vector<int32> Expected;
	for (std::size_t Piece = 0; Piece < Timing.Pieces.size(); ++Piece)
	{
		Expected.insert(Expected.end(), static_cast<std::size_t>(Timing.Pieces[Piece]), static_cast<int32>(Piece) * 8);
	}
	if (!bLoad)
	{
		Expected.push_back(static_cast<int32>(Timing.Pieces.size()) * 8);
	}
	CHECK(Widths == Expected);
	CHECK(Widths.back() == 248);
	CHECK(bComplete);
	CHECK(Effects == std::vector<uint8>{0xE0, 0xE1, 0x8F});
	CHECK(DoneSounds == 1);
}
