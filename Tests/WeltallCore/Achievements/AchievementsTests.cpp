#include "Achievements/Achievements.h"
#include "Achievements/DiscHash.h"
#include "Game/AchievementBanner.h"
#include "Game/GameSession.h"
#include "Game/SaveStateSlots.h"
#include "Game/StateNotice.h"
#include "Media/Iso9660.h"
#include "Support/AchievementServer.h"
#include "Support/GameDiscs.h"
#include "Support/PlayedRun.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	/** A player's achievements at the stand-in service, and what the log was told. */
	struct FPlayerAtServer
	{
		explicit FPlayerAtServer(const std::filesystem::path& Folder)
			: Achievements(Server, "1.2.3", Folder, [this](EReport, const std::string& Line) { Lines.push_back(Line); })
		{
		}

		/** Lets what was asked be answered, and what that asks for in turn. */
		void Wait()
		{
			for (int32 Times = 0; Times < 8; ++Times)
			{
				Achievements.Update(0.1);
			}
		}

		void SignIn()
		{
			REQUIRE(Achievements.SignIn("Fei", "Slam"));
			Wait();
		}

		EAchievementsState State() const { return Achievements.Status().State; }

		Testing::FAchievementServer Server;
		std::vector<std::string> Lines;
		FAchievements Achievements;
	};

	/** The game played with its achievements followed. */
	struct FFollowedRun final : Testing::FPlayedRun
	{
		FFollowedRun(const FIso9660& Disc, FAchievements& Achievements, const FPlayerSettings& Settings = {}) : FPlayedRun(Disc, Settings)
		{
			Run->SetAchievements(&Achievements);
		}
	};
}

TEST_CASE("Nothing is asked of RetroAchievements until the player signs in, and nothing after they sign out", "[Achievements]")
{
	const Testing::FTestFolder Folder("WeltallAchievementsSignIn");
	{
		FPlayerAtServer Player(Folder.Path);
		Player.Wait();
		CHECK(Player.Server.Asked.empty());
		CHECK(Player.Achievements.Status() == FAchievementsStatus{});
		CHECK_FALSE(Player.Achievements.SignIn("", "Slam"));
		CHECK_FALSE(Player.Achievements.SignIn("Fei", ""));
		CHECK(Player.Server.Asked.empty());

		REQUIRE(Player.Achievements.SignIn("Fei", "Slam"));
		CHECK(Player.State() == EAchievementsState::SigningIn);
		CHECK_FALSE(Player.Achievements.SignIn("Fei", "Slam"));
		Player.Wait();
		// Signed in, with no disc yet whose achievements could be asked for.
		CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::Loading, ESignInProblem::None, "Fei"});
		CHECK(Folder.Read("Account.txt") == "Fei\nRelics\n");
	}
	{
		// The next session signs in by itself, by the token.
		FPlayerAtServer Player(Folder.Path);
		CHECK(Player.Achievements.Status().Player == "Fei");
		Player.Wait();
		CHECK(Player.State() == EAchievementsState::Loading);
		CHECK(Player.Server.WasAsked("login2", "t=Relics"));
		CHECK_FALSE(Player.Server.WasAsked("login2", "p=Slam"));

		Player.Achievements.SignOut();
		CHECK(Player.Achievements.Status() == FAchievementsStatus{});
		CHECK(Folder.Read("Account.txt") == "(none)");
		const std::size_t Asked = Player.Server.Asked.size();
		Player.Wait();
		CHECK(Player.Server.Asked.size() == Asked);
	}
}

TEST_CASE("A sign-in that fails says whether it was turned down or not answered", "[Achievements]")
{
	const Testing::FTestFolder Folder("WeltallAchievementsRefused");
	FPlayerAtServer Player(Folder.Path);
	REQUIRE(Player.Achievements.SignIn("Fei", "Slamm"));
	Player.Wait();
	CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::SignedOut, ESignInProblem::Refused});
	for (const std::string& Line : Player.Lines)
	{
		CHECK(Line.find("Slamm") == std::string::npos);
	}

	Player.Server.bReached = false;
	REQUIRE(Player.Achievements.SignIn("Fei", "Slam"));
	Player.Wait();
	CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::SignedOut, ESignInProblem::Unreachable});
	Player.Server.bReached = true;
	Player.SignIn();
	CHECK(Player.State() == EAchievementsState::Loading);
}

TEST_CASE("A sign-in kept from before outlasts a service that is away, and not one that turns it down", "[Achievements]")
{
	const Testing::FTestFolder Folder("WeltallAchievementsAway");
	Folder.Put("Account.txt", "Fei\nRelics\n");
	{
		FPlayerAtServer Player(Folder.Path);
		Player.Server.bReached = false;
		// The first question went out as the program started, and was answered: the service is gone at the next.
		Player.Achievements.Update(0.1);
		REQUIRE(Player.State() == EAchievementsState::Loading);
	}
	{
		Folder.Put("Account.txt", "Fei\nOutdated\n");
		FPlayerAtServer Player(Folder.Path);
		Player.Wait();
		CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::SignedOut, ESignInProblem::Refused});
		CHECK(Folder.Read("Account.txt") == "(none)");
	}
}

TEST_CASE("RetroAchievements knows a disc by its boot program", "[Achievements][Content]")
{
	SECTION("the USA release's")
	{
		REQUIRE_DISC(First, EDiscRelease::UsaDisc1);
		CHECK(AchievementsHash(*First) == "1bde22c83a069c43cb32b8521bfdf7ae");
		REQUIRE_DISC(Second, EDiscRelease::UsaDisc2);
		CHECK(AchievementsHash(*Second) == "02ba8ee8c226923babe876bdf3a8f401");
	}
	SECTION("the undub's")
	{
		REQUIRE_DISC(Second, EDiscRelease::UndubDisc2);
		CHECK(AchievementsHash(*Second) == "781475361fb1aeed58c06a26c131b4b6");
	}
}

TEST_CASE("Achievements are unlocked by the game played, told and reported once", "[Achievements][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const Testing::FTestFolder Folder("WeltallAchievementsUnlock");
	FPlayerAtServer Player(Folder.Path);
	FFollowedRun Game(*Disc, Player.Achievements);
	REQUIRE_FALSE(Game.Run->EnterField(15));
	// The disc is the run's to insert, and nothing is asked for it before the player signs in.
	Game.Play(4);
	CHECK(Player.Server.Asked.empty());
	Player.SignIn();
	CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::Ready, ESignInProblem::None, "Fei", 1, 3});

	std::vector<FAchievement> List = Player.Achievements.List();
	REQUIRE(List.size() == 3);
	CHECK(List[0].Title == "Ten");
	CHECK(List[0].Points == 10);
	CHECK_FALSE(List[0].bUnlocked);
	CHECK(List[2].Title == "Before");
	CHECK(List[2].Description == "Unlocked before.");
	CHECK(List[2].bUnlocked);

	const FAchievementBanner& Banner = Game.Run->UnlockBanner();
	CHECK_FALSE(Banner.IsShown());
	REQUIRE_FALSE(Game.Run->EnterField(15));
	Game.Play(40);
	CHECK(Banner.IsShown());
	// Its picture came from the service meanwhile.
	CHECK(Banner.WantedPicture().empty());
	CHECK(Player.Server.PicturesAsked == 1);
	CHECK(Player.Server.WasAsked("awardachievement", "a=2"));
	Player.Wait();
	CHECK(Player.Achievements.Status().Unlocked == 2);
	List = Player.Achievements.List();
	CHECK_FALSE(List[0].bUnlocked);
	CHECK(List[0].Title == "Patience");
	CHECK_FALSE(List[0].Progress.empty());

	// A console started again reaches the same moment, with nothing left to unlock at it.
	Game.Play(360);
	REQUIRE_FALSE(Banner.IsShown());
	REQUIRE_FALSE(Game.Run->EnterField(15));
	Game.Play(40);
	CHECK_FALSE(Banner.IsShown());
	CHECK(std::ranges::count_if(Player.Server.Asked, [](const FWebQuery& Query) { return Query.Form.find("r=awardachievement") != std::string::npos; }) == 1);

	// The service's word to a client it does not know, after 300 of the game's frames, is for the log.
	Game.Play(700);
	CHECK_FALSE(Banner.IsShown());
	CHECK(std::ranges::any_of(Player.Lines, [](const std::string& Line) { return Line.find("Unknown Emulator") != std::string::npos; }));
}

TEST_CASE("An unlock is neither shown nor heard where the player wants neither", "[Achievements][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const Testing::FTestFolder Folder("WeltallAchievementsQuiet");
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.InsertDisc(*Disc);
	Player.SignIn();
	FPlayerSettings Settings;
	Settings.bAchievementMessages = false;
	FFollowedRun Game(*Disc, Player.Achievements, Settings);
	REQUIRE_FALSE(Game.Run->EnterField(15));
	Game.Play(40);
	CHECK(Player.Achievements.Status().Unlocked == 2);
	CHECK_FALSE(Game.Run->UnlockBanner().IsShown());
}

TEST_CASE("The states' keys keep what is counted beside the state, and a game loaded in play starts it anew", "[Achievements][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const Testing::FTestFolder Folder("WeltallAchievementsKeys");
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.InsertDisc(*Disc);
	Player.SignIn();
	FFollowedRun Game(*Disc, Player.Achievements);
	FSaveStateSlots Slots(Folder.Path);
	Game.Run->SetSaveStates(&Slots);
	REQUIRE_FALSE(Game.Run->EnterField(15));
	const auto Progress = [&]() { return Player.Achievements.List()[0].Progress; };
	Game.Play(1500);
	Game.Run->PressPortKey(EControlAction::SaveState);
	REQUIRE(std::filesystem::exists(Slots.File(1)));
	const std::string AsSaved = Progress();
	Game.Play(1500);
	REQUIRE(Progress() != AsSaved);
	Game.Run->PressPortKey(EControlAction::LoadState);
	CHECK(Progress() == AsSaved);

	Game.Run->Session()->GameLoaded();
	Game.Play(4);
	CHECK(Progress() != AsSaved);
}

TEST_CASE("What is counted toward an achievement goes with a save state, and with no other", "[Achievements][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const Testing::FTestFolder Folder("WeltallAchievementsStates");
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.InsertDisc(*Disc);
	Player.SignIn();
	FFollowedRun Game(*Disc, Player.Achievements);
	REQUIRE_FALSE(Game.Run->EnterField(15));
	const auto Progress = [&]() { return Player.Achievements.List()[0].Title == "Patience" ? Player.Achievements.List()[0].Progress : std::string("(another)"); };
	Game.Play(1200);
	const std::string AsSaved = Progress();
	REQUIRE(AsSaved != "(another)");

	Folder.Put("Slot 1.state", "the state");
	Player.Achievements.SaveProgress(Folder.Path / "Slot 1.state");
	Game.Play(1200);
	REQUIRE(Progress() != AsSaved);
	Player.Achievements.LoadProgress(Folder.Path / "Slot 1.state");
	CHECK(Progress() == AsSaved);

	// Another state has taken its place since, as one written while signed out does.
	Folder.Put("Slot 1.state", "another state");
	Player.Achievements.LoadProgress(Folder.Path / "Slot 1.state");
	CHECK(Progress() != AsSaved);
	Player.Achievements.LoadProgress(Folder.Path / "Slot 2.state");
	CHECK(Progress() != AsSaved);
}

TEST_CASE("The second disc goes on with the first's achievements", "[Achievements][Content]")
{
	REQUIRE_DISC(First, EDiscRelease::UsaDisc1);
	REQUIRE_DISC(Second, EDiscRelease::UsaDisc2);
	const Testing::FTestFolder Folder("WeltallAchievementsDiscs");
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.InsertDisc(*First);
	Player.SignIn();
	REQUIRE(Player.State() == EAchievementsState::Ready);
	Player.Achievements.InsertDisc(*Second);
	Player.Wait();
	CHECK(Player.State() == EAchievementsState::Ready);
	CHECK(Player.Achievements.List().size() == 3);
	CHECK(Player.Server.WasAsked("gameid", "m=02ba8ee8c226923babe876bdf3a8f401"));
	CHECK(std::ranges::none_of(Player.Lines, [](const std::string& Line) { return Line.find("disc change") != std::string::npos; }));
}

TEST_CASE("A disc RetroAchievements does not know has the achievements of the release it is a copy of", "[Achievements][Content]")
{
	REQUIRE_DISC(Copy, EDiscRelease::UndubDisc1);
	const Testing::FTestFolder Folder("WeltallAchievementsCopy");
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.InsertDisc(*Copy);
	Player.SignIn();
	Player.Wait();
	// Its own hash first, the USA release's where the service has nothing for it.
	CHECK(Player.Server.WasAsked("achievementsets", "m=8f7e7f7bcc075fff91cc46aabff4c42a"));
	CHECK(Player.State() == EAchievementsState::Ready);

	FPlayerAtServer Other(Folder.Path);
	Other.Server.bKnowsDiscs = false;
	Other.Achievements.InsertDisc(*Copy);
	Other.Wait();
	Other.Wait();
	CHECK(Other.State() == EAchievementsState::UnknownDisc);
	CHECK(Other.Achievements.List().empty());
}

TEST_CASE("The achievements' pictures are fetched once and kept", "[Achievements][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const Testing::FTestFolder Folder("WeltallAchievementsPictures");
	for (const int32 Fetched : {1, 0})
	{
		FPlayerAtServer Player(Folder.Path);
		Player.Achievements.InsertDisc(*Disc);
		if (Fetched == 1)
		{
			Player.SignIn();
		}
		else
		{
			Player.Wait();
		}
		REQUIRE(Player.Achievements.List().size() == 3);
		Player.Achievements.Badge("00002");
		Player.Wait();
		const FImageRgba8* const Picture = Player.Achievements.Badge("00002");
		REQUIRE(Picture != nullptr);
		CHECK(Picture->Width == 64);
		CHECK(Player.Server.PicturesAsked == Fetched);
		// One of an address that is not secure is not asked for, nor one nobody named.
		CHECK(Player.Achievements.Badge("00003") == nullptr);
		CHECK(Player.Achievements.Badge("../Account") == nullptr);
		Player.Wait();
		CHECK(Player.Server.PicturesAsked == Fetched);
	}
}
