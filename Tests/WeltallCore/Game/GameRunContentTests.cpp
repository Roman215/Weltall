#include "Battle/BattleRuntime.h"
#include "Field/FieldPlayerCamera.h"
#include "Game/BattleGameProgram.h"
#include "Game/DeathblowListScreen.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Game/GamePace.h"
#include "Game/GameRun.h"
#include "Game/GameSession.h"
#include "Game/GameStaging.h"
#include "Game/MessageLogScreen.h"
#include "Game/SaveStateSlots.h"
#include "Game/StateNotice.h"
#include "Media/Iso9660.h"
#include "Support/GameDiscs.h"
#include "Support/PlayedRun.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

using namespace Weltall;

// The game as a frontend runs it, display frame by display frame: its restarts, its save states, its message log.

namespace
{
	constexpr FPadState Down{FPadState::Bit(EPadButton::Down)};
	constexpr FPadState SoftReset{static_cast<uint16>(FPadState::Bit(EPadButton::L1) | FPadState::Bit(EPadButton::R1) | FPadState::Bit(EPadButton::Start)
		| FPadState::Bit(EPadButton::Select))};
	/** Map 15: a forest the leader can walk in at once. */
	constexpr uint16 ForestMap = 15;
	/** The Normal Menu. */
	constexpr uint8 NormalMenu = 0;

	std::filesystem::path EmptyStates(const char* Name)
	{
		const std::filesystem::path Folder = std::filesystem::temp_directory_path() / Name;
		std::error_code Error;
		std::filesystem::remove_all(Folder, Error);
		return Folder;
	}
}

TEST_CASE("A game run shows the notice from its power-on, and the pad's soft reset starts its console again with the player's settings", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	Testing::FPlayedRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->PowerOn());
	CHECK(Game.Consoles == 1);
	CHECK(Game.Frames == 1);
	CHECK(Game.Run->Loop()->Stage() == EGameLoopStage::Boot);

	// A display frame at 60 Hz is a little less than one of the console's vertical blanks: the display lies past the frame before.
	Game.Play(1);
	CHECK(Game.Run->FrameAlpha() > 0.9f);
	CHECK(Game.Run->FrameAlpha() <= 1.0f);
	Game.Play(180);
	CHECK(Game.Run->Loop()->Program() == EGameProgram::Movie);
	CHECK(Game.Told(EReport::Note, "Now running"));

	FPlayerSettings Changed = Game.Run->Settings();
	Changed.BattleSpeed = EBattleSpeed::Double;
	Game.Run->ApplySettings(Changed);
	Game.Play(4, SoftReset);
	REQUIRE(Game.Consoles == 2);
	CHECK(Game.Told(EReport::Note, "The console starts again"));
	CHECK(Game.Run->Loop()->Stage() == EGameLoopStage::Boot);
	CHECK(Game.Run->Settings().BattleSpeed == EBattleSpeed::Double);
}

TEST_CASE("The states' keys save the running game and load it into a console started again, each telling what it did", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FSaveStateSlots Slots(EmptyStates("WeltallGameRunStates"));
	Testing::FPlayedRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Play(300);
	REQUIRE(Game.Field().Runtime().Context().bFieldRunning);

	// Without the slots the keys do nothing.
	Game.Run->PressPortKey(EControlAction::SaveState);
	CHECK_FALSE(Game.Run->Notice().IsShown());
	Game.Run->SetSaveStates(&Slots);
	Game.Run->PressPortKey(EControlAction::LoadState);
	CHECK(Game.Run->Notice().IsShown());
	CHECK(Game.Consoles == 1);

	Game.Run->PressPortKey(EControlAction::SaveState);
	REQUIRE(std::filesystem::exists(Slots.File(1)));
	const uint32 Saved = Game.Run->Session()->Game().PlayTime();
	Game.Play(120);
	CHECK(Game.Run->Session()->Game().PlayTime() > Saved);
	Game.Run->PressPortKey(EControlAction::LoadState);
	REQUIRE(Game.Consoles == 2);
	CHECK(Game.Run->Session()->Game().PlayTime() == Saved);
	CHECK(Game.Field().Runtime().Context().RunningMap == ForestMap);
	CHECK(Game.Told(EReport::Note, "Save state slot 1 loaded"));
	Game.Play(60);
	CHECK(Game.Run->Session()->Game().PlayTime() > Saved);

	Game.Run->PressPortKey(EControlAction::NextStateSlot);
	CHECK(Slots.Chosen() == 2);
	Game.Run->PressPortKey(EControlAction::PreviousStateSlot);
	CHECK(Slots.Chosen() == 1);
}

TEST_CASE("While the message log is open the game stands still, and the buttons that closed it reach the game once let go", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FSaveStateSlots Slots(EmptyStates("WeltallGameRunLogStates"));
	Testing::FPlayedRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Run->SetSaveStates(&Slots);
	Game.Play(300);
	REQUIRE(Game.Field().Runtime().Context().bFieldRunning);

	Game.Run->PressPortKey(EControlAction::MessageLog);
	REQUIRE(Game.Run->HoldsGame());
	REQUIRE(Game.Run->OpenMessageLog() != nullptr);
	const int32 Before = Game.Frames;
	Game.Play(30, Down);
	CHECK(Game.Frames == Before);
	// The states' keys wait, and the wheel is the log's.
	Game.Run->PressPortKey(EControlAction::SaveState);
	CHECK_FALSE(std::filesystem::exists(Slots.File(1)));
	FFieldViewInput Wheel;
	Wheel.Wheel = 1.0f;
	Game.Run->AddViewInput(Wheel);

	const auto Leader = [&]
	{
		const FEventContext& Context = Game.Field().Runtime().Context();
		return Context.States[Context.LeaderActor].Position;
	};
	const auto Stood = Leader();
	Game.Run->PressPortKey(EControlAction::MessageLog);
	CHECK_FALSE(Game.Run->HoldsGame());
	// Down is still held from the log: the leader stands until it is let go and pressed again.
	Game.Play(30, Down);
	CHECK(Game.Frames > Before);
	CHECK(Leader() == Stood);
	Game.Play(2);
	Game.Play(30, Down);
	CHECK(Leader() != Stood);
}

TEST_CASE("The speed's own keys step the field's speed and a battle's, and leave the field's camera its buttons", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	constexpr FPadState L1{FPadState::Bit(EPadButton::L1)};
	constexpr FPadState R1{FPadState::Bit(EPadButton::R1)};
	Testing::FPlayedRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Play(300);
	REQUIRE(Game.Field().Runtime().Context().bFieldRunning);
	const auto FieldSpeed = [&] { return Game.Run->Loop()->ExplorationSpeed(); };
	const auto Yaw = [&] { return Game.Field().Runtime().Context().Camera.GoalViewYaw; };
	const auto Press = [&](FPadState Buttons)
	{
		Game.Play(12, Buttons);
		Game.Play(30);
	};

	// Without Field fast-forward the field keeps its pace.
	FPlayerSettings Settings = Game.Run->Settings();
	Settings.Controls.SetKeys(EControlAction::SpeedUp, {"F3"});
	Game.Run->ApplySettings(Settings);
	Game.Run->PressPortKey(EControlAction::SpeedUp);
	CHECK(FieldSpeed() == EBattleSpeed::Normal);

	Settings.Controls.SetKeys(EControlAction::SpeedUp, {});
	Settings.Balance.bExplorationFastForward = true;
	Game.Run->ApplySettings(Settings);
	const auto Before = Yaw();
	CHECK(Game.Run->UsesShouldersForSpeed());
	Press(R1);
	CHECK(FieldSpeed() == EBattleSpeed::Double);
	CHECK(Yaw() == Before);
	Press(L1);
	REQUIRE(FieldSpeed() == EBattleSpeed::Normal);
	Settings.Controls.SetKeys(EControlAction::SpeedUp, {"F3"});
	Game.Run->ApplySettings(Settings);
	CHECK_FALSE(Game.Run->UsesShouldersForSpeed());

	// The camera's button turns the view and steps nothing.
	Press(R1);
	CHECK(FieldSpeed() == EBattleSpeed::Normal);
	CHECK(Yaw() != Before);

	// A key for one way alone goes round.
	Game.Run->PressPortKey(EControlAction::SpeedUp);
	CHECK(FieldSpeed() == EBattleSpeed::Double);
	CHECK(GamePace(*Game.Run->Loop(), Game.Run->Settings()) == 2);
	Game.Run->PressPortKey(EControlAction::SpeedUp);
	CHECK(FieldSpeed() == EBattleSpeed::Quadruple);
	Game.Run->PressPortKey(EControlAction::SpeedUp);
	CHECK(FieldSpeed() == EBattleSpeed::Normal);

	// With both, each stops at its end.
	Settings.Controls.SetKeys(EControlAction::SlowDown, {"F2"});
	Game.Run->ApplySettings(Settings);
	Game.Run->PressPortKey(EControlAction::SlowDown);
	CHECK(FieldSpeed() == EBattleSpeed::Normal);
	for (int32 Times = 0; Times < 3; ++Times)
	{
		Game.Run->PressPortKey(EControlAction::SpeedUp);
	}
	CHECK(FieldSpeed() == EBattleSpeed::Quadruple);
	Game.Run->PressPortKey(EControlAction::SlowDown);
	CHECK(FieldSpeed() == EBattleSpeed::Double);

	// The message log takes the keys while it is open.
	Game.Run->PressPortKey(EControlAction::MessageLog);
	REQUIRE(Game.Run->HoldsGame());
	Game.Run->PressPortKey(EControlAction::SpeedUp);
	CHECK(FieldSpeed() == EBattleSpeed::Double);
	Game.Run->PressPortKey(EControlAction::MessageLog);
	CHECK_FALSE(Game.Run->HoldsGame());

	// A battle's speed is its own, which the camera's buttons step beside the keys.
	REQUIRE(RequestBattle(Game.Run->Loop(), 0, 0));
	for (int32 Waited = 0; Waited < 2000 && !IsBattleFought(*Game.Run->Loop()); ++Waited)
	{
		Game.Play(1);
	}
	REQUIRE(IsBattleFought(*Game.Run->Loop()));
	REQUIRE(Game.Run->Settings().BattleSpeed == EBattleSpeed::Normal);
	Game.Run->PressPortKey(EControlAction::SpeedUp);
	Game.Play(2);
	CHECK(Game.Run->Settings().BattleSpeed == EBattleSpeed::Double);
	Game.Play(4, R1);
	CHECK(Game.Run->Settings().BattleSpeed == EBattleSpeed::Quadruple);
	Game.Play(2);
	Game.Run->PressPortKey(EControlAction::SlowDown);
	Game.Play(2);
	CHECK(Game.Run->Settings().BattleSpeed == EBattleSpeed::Double);
	CHECK(FieldSpeed() == EBattleSpeed::Double);
}

TEST_CASE("The Deathblow list opens over a battle being fought alone, which stands still under it", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	Testing::FPlayedRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Play(300);
	REQUIRE(Game.Field().Runtime().Context().bFieldRunning);
	Game.Run->PressPortKey(EControlAction::DeathblowList);
	CHECK_FALSE(Game.Run->HoldsGame());

	REQUIRE(RequestBattle(Game.Run->Loop(), 0, 0));
	const auto IsMembersTurn = [&] {
		const FBattleGameProgram* const Battle = Game.Run->Loop()->Battle();
		return Battle != nullptr && Battle->Runtime().Context().Party.Depth > 0;
	};
	for (int32 Waited = 0; Waited < 2000 && !IsMembersTurn(); ++Waited)
	{
		Game.Play(1);
	}
	REQUIRE(IsMembersTurn());
	Game.Run->PressPortKey(EControlAction::DeathblowList);
	REQUIRE(Game.Run->OpenDeathblowList() != nullptr);
	CHECK(Game.Run->OpenDeathblowList()->ShownSlot() == Game.Run->Loop()->Battle()->Runtime().Context().Party.Actor);
	CHECK(Game.Run->HoldsGame());
	const int32 Before = Game.Frames;
	Game.Play(30);
	CHECK(Game.Frames == Before);
	// The message log waits while the list is open.
	Game.Run->PressPortKey(EControlAction::MessageLog);
	CHECK(Game.Run->OpenMessageLog() == nullptr);
	Game.Run->PressPortKey(EControlAction::DeathblowList);
	CHECK_FALSE(Game.Run->HoldsGame());
	Game.Play(4);
	CHECK(Game.Frames > Before);

	Game.Run->PressPortKey(EControlAction::DeathblowList);
	REQUIRE(Game.Run->HoldsGame());
	Game.Play(1);
	Game.Play(1, FPadState{FPadState::Bit(EPadButton::Circle)});
	CHECK_FALSE(Game.Run->HoldsGame());
}

TEST_CASE("A game run that reaches what the port does not run stops once, reported and told, and keeps still", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	Testing::FPlayedRun Game(*Disc);
	// A game without the Menu program stops as the field opens a menu.
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap, [](FGameSession& Staged) { Staged.SetMenus(nullptr); }));
	std::vector<std::string> Stops;
	Game.Run->SetStopped([&](const FError& Error) { Stops.push_back(Error.Message); });
	Game.Play(300);
	REQUIRE_FALSE(Game.Run->HasStopped());
	REQUIRE(RequestMenu(Game.Run->Loop(), NormalMenu, 0));
	Game.Play(120);
	REQUIRE(Game.Run->HasStopped());
	REQUIRE(Stops.size() == 1);
	CHECK(Game.Told(EReport::Error, Stops.front()));
	CHECK(Game.Run->FrameAlpha() == 1.0f);
	const int32 Before = Game.Frames;
	Game.Play(60);
	CHECK(Game.Frames == Before);
	CHECK(Stops.size() == 1);
	CHECK_FALSE(Game.Run->Motors()[0]);
}

TEST_CASE("A game run gives the player's framing and battle speed back to whoever keeps the settings", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	Testing::FPlayedRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	int32 Moves = 0;
	Game.Run->SetCameraMoved([&](const FFieldCameraOffsets& Field, const FWorldMapCameraOffsets&)
	{
		++Moves;
		CHECK(Field == Game.Run->Settings().Camera);
	});
	Game.Play(300);
	CHECK(Moves == 0);
	FFieldViewInput Closer;
	Closer.Zoom = 0.5f;
	Game.Run->AddViewInput(Closer);
	Game.Play(60);
	CHECK(Moves > 0);
}
