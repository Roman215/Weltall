#include "Game/GameSession.h"
#include "Media/DiscModFiles.h"
#include "Support/GameDiscs.h"
#include "Support/GameLoopSession.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

TEST_CASE("The session's balance is the player's, its rules rebalanced where the mod files in use are made for them", "[Game][Content][Balance]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	auto Game = Testing::FGameLoopSession::Start(*Disc);
	FGameSession& Session = *Game->Session;
	CHECK(Session.Balance() == FGameBalance{});
	FPlayerSettings Settings = Session.Settings();
	Settings.Balance.ArenaRules = EArenaRules::Expert;
	Session.SetSettings(Settings);
	CHECK(Session.Balance() == Settings.Balance);

	FModProgramChanges Changes;
	Changes.bPerfectWorksRebalance = true;
	Changes.PerfectWorksArena = EArenaRules::Basic;
	const Testing::FModFilesGiven Given(*Disc, FDiscModFiles::Make(Session.Index(), 1, {}, Changes));
	CHECK(Session.Balance().BattleRules == EBattleRules::Rebalanced);
	CHECK(Session.Balance().ArenaRules == EArenaRules::Basic);
	CHECK(Session.Settings().Balance.BattleRules == EBattleRules::Original);
}
