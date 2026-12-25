#include "Host/SettingsKeeper.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	constexpr const char* File = "Weltall/Settings.txt";

	EBattleSpeed KeptSpeed(const Testing::FTestFolder& Folder)
	{
		const auto Kept = ReadSettingsFile(Folder.Path / File);
		REQUIRE(Kept);
		return Kept->BattleSpeed;
	}
}

TEST_CASE("The first start writes every setting, and a later one reads them however an editor saved them", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallSettings");
	CHECK_FALSE(ReadSettingsFile(Folder.Path / File));
	{
		const FSettingsKeeper Keeper(Folder.Path / File, nullptr);
		CHECK_FALSE(Keeper.HasUnsaved());
	}
	CHECK(Folder.Read(File) == WritePlayerSettings(FPlayerSettings{}));
	Folder.Put(File, "\xEF\xBB\xBFgame.battle_speed = 2x\r\ndiscs.folder = D:/Discs\r\n");
	{
		const FSettingsKeeper Keeper(Folder.Path / File, nullptr);
		CHECK(Keeper.Settings().BattleSpeed == EBattleSpeed::Double);
		CHECK(Keeper.Settings().DiscFolder == "D:/Discs");
	}
	// Reading alone writes nothing: the file stays as the player left it.
	CHECK(Folder.Read(File).starts_with("\xEF\xBB\xBF"));
}

TEST_CASE("The controls are the played game's, and what follows the settings is told as the game changes them", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallSettingsControls");
	int32 Told = 0;
	FSettingsKeeper Keeper(Folder.Path / File, nullptr);
	Keeper.SetChanged([&Told]() { ++Told; });
	CHECK(Keeper.PlayedControls() == FControlBindings::Defaults().ForGame(false));
	Keeper.SetJapaneseCommands(false);
	CHECK(Told == 0);
	Keeper.SetJapaneseCommands(true);
	CHECK(Told == 1);
	CHECK(Keeper.PlayedControls() == FControlBindings::Defaults().ForGame(true));
	FPlayerSettings Settings;
	Settings.Controls.ChangeButtonLayout(EButtonLayout::CircleConfirms);
	Keeper.Follow(Settings);
	CHECK(Keeper.PlayedControls() == Settings.Controls.ForGame(true));
	// The player's own are kept as they are, for any game.
	CHECK(Keeper.Settings().Controls == Settings.Controls);
}

TEST_CASE("The player's changes are written and told, and keep the disc folder", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallSettingsChanges");
	int32 Told = 0;
	FSettingsKeeper Keeper(Folder.Path / File, nullptr);
	Keeper.SetChanged([&Told]() { ++Told; });
	Keeper.KeepDiscFolder("D:/Discs");
	CHECK(Told == 1);

	FPlayerSettings Settings;
	Settings.BattleSpeed = EBattleSpeed::Double;
	Keeper.Change(Settings);
	CHECK(Told == 2);
	CHECK(KeptSpeed(Folder) == EBattleSpeed::Double);
	CHECK(ReadSettingsFile(Folder.Path / File)->DiscFolder == "D:/Discs");

	// While the options screen is open, a change is written once it has rested.
	Settings.BattleSpeed = EBattleSpeed::Normal;
	Keeper.Follow(Settings);
	CHECK(Told == 3);
	CHECK(Keeper.HasUnsaved());
	Keeper.Advance(1.0);
	CHECK(KeptSpeed(Folder) == EBattleSpeed::Double);
	Keeper.Advance(1.0);
	CHECK(KeptSpeed(Folder) == EBattleSpeed::Normal);
	CHECK_FALSE(Keeper.HasUnsaved());
}

TEST_CASE("What the game keeps by itself is written once it rests, or as the keeper goes, and told to nobody", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallSettingsPlayed");
	{
		FSettingsKeeper Keeper(Folder.Path / File, nullptr);
		Keeper.SetChanged([]() { FAIL("told"); });
		Keeper.KeepBattleSpeed(Keeper.Settings().BattleSpeed);
		Keeper.KeepCameraOffsets(Keeper.Settings().Camera, Keeper.Settings().WorldMapCamera);
		CHECK_FALSE(Keeper.HasUnsaved());

		FFieldCameraOffsets Moved = Keeper.Settings().Camera;
		Moved.Turn += 10.0f;
		Keeper.KeepCameraOffsets(Moved, Keeper.Settings().WorldMapCamera);
		Keeper.Advance(1.5);
		// The view moved again before it had rested.
		Moved.Turn += 10.0f;
		Keeper.KeepCameraOffsets(Moved, Keeper.Settings().WorldMapCamera);
		Keeper.Advance(1.5);
		CHECK(Keeper.HasUnsaved());
		Keeper.Advance(0.5);
		CHECK_FALSE(Keeper.HasUnsaved());
		CHECK(ReadSettingsFile(Folder.Path / File)->Camera == Moved);

		Keeper.KeepGraphics(EGraphicsApi::DirectX11);
		CHECK(ReadSettingsFile(Folder.Path / File)->Display.Graphics == EGraphicsApi::DirectX11);
		Keeper.KeepBattleSpeed(EBattleSpeed::Quadruple);
		CHECK(KeptSpeed(Folder) == EBattleSpeed::Normal);
	}
	CHECK(KeptSpeed(Folder) == EBattleSpeed::Quadruple);
}

TEST_CASE("Settings that cannot be written are reported and still in use", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallSettingsBlocked");
	Folder.Put("Weltall", "a file where the folder goes");
	std::vector<EReport> Reported;
	FSettingsKeeper Keeper(Folder.Path / File, [&Reported](EReport Kind, const std::string&) { Reported.push_back(Kind); });
	FPlayerSettings Settings;
	Settings.BattleSpeed = EBattleSpeed::Double;
	Keeper.Change(Settings);
	CHECK(Reported == std::vector<EReport>{EReport::Error, EReport::Error});
	CHECK(Keeper.Settings().BattleSpeed == EBattleSpeed::Double);
}
