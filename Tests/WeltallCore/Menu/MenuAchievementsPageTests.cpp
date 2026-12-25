#include "Game/PlayerSettings.h"
#include "Host/PlayerTyping.h"
#include "Menu/MenuAchievementsPage.h"
#include "Menu/OptionsText.h"
#include "Support/MenuAchievements.h"
#include "Support/PressedKeys.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Weltall;
namespace Text = OptionsText::Achievements;

namespace
{
	struct FShownPage
	{
		std::vector<FSettingsRow> Rows() const { return Page.Rows(Settings); }
		std::string Value(std::size_t Row) const { return Rows().at(Row).Value; }

		Testing::FMenuAchievements Achievements;
		FPlayerTyping Typing;
		Testing::FPressedKeys Keys;
		FPlayerSettings Settings;
		FMenuAchievementsPage Page{Achievements, Typing, Keys};
	};
}

TEST_CASE("Signing in goes from the name to the password to the question, and the password is not shown", "[Menu][Achievements]")
{
	FShownPage Shown;
	FMenuAchievementsPage& Page = Shown.Page;
	REQUIRE(Shown.Rows().size() == 3);
	CHECK(Page.Title() == "RetroAchievements");
	CHECK_FALSE(Page.Step(0, Shown.Settings));

	// Sign in with nothing typed yet goes to the name.
	REQUIRE(Page.Activate(2));
	CHECK(Page.TypingRow() == 0);
	CHECK(Shown.Keys.bListening);
	CHECK(Shown.Rows()[0].bTyping);
	Shown.Typing.Add(" Fei_");
	Shown.Typing.Erase();
	CHECK(Page.Refresh(0));
	CHECK(Shown.Value(0) == " Fei");
	CHECK_FALSE(Page.Refresh(0));
	// Letters pressed are the text's, and end nothing.
	Shown.Keys.Press("E");
	Shown.Keys.Press("Down");
	CHECK_FALSE(Page.Refresh(0));
	Shown.Keys.Press("Enter");
	CHECK(Page.Refresh(0));
	CHECK_FALSE(Page.WasTypingStopped());
	CHECK(Shown.Value(0) == "Fei");
	CHECK(Page.TypingRow() == 1);
	CHECK(Shown.Typing.IsSecret());

	Shown.Typing.Add("Sl\xC3\xA1m");
	CHECK(Page.Refresh(1));
	CHECK(Shown.Value(1) == "....");
	Shown.Keys.Press("Escape");
	CHECK(Page.Refresh(1));
	CHECK(Page.WasTypingStopped());
	CHECK_FALSE(Page.TypingRow());
	CHECK(Page.TypingEndedOn() == 1);
	CHECK_FALSE(Shown.Keys.bListening);
	CHECK(Shown.Typing.Text().empty());
	CHECK(Shown.Achievements.SignedInWith.first.empty());
	// What was typed stays, to sign in with.
	REQUIRE(Page.Activate(2));
	CHECK(Shown.Achievements.SignedInWith == std::pair<std::string, std::string>("Fei", "Sl\xC3\xA1m"));
	CHECK(Shown.Value(2) == Text::SigningIn);
	CHECK_FALSE(Page.Activate(2));
	CHECK_FALSE(Page.Activate(0));
}

TEST_CASE("A sign-in that fails is told on its row, and one that goes through shows the account", "[Menu][Achievements]")
{
	FShownPage Shown;
	FMenuAchievementsPage& Page = Shown.Page;
	REQUIRE(Page.Activate(0));
	Shown.Typing.Add("Fei");
	Page.Refresh(0);
	Shown.Keys.Press("Gamepad_FaceButton_Bottom");
	Page.Refresh(0);
	Shown.Typing.Add("Slamm");
	Page.Refresh(1);
	Shown.Typing.Close(ETypingEnd::Done);
	CHECK(Page.Refresh(1));
	CHECK(Page.TypingEndedOn() == 2);
	CHECK(Shown.Achievements.SignedInWith.second == "Slamm");

	Shown.Achievements.Now = {EAchievementsState::SignedOut, ESignInProblem::Refused};
	const uint32 View = Page.View();
	CHECK(Page.Refresh(2));
	CHECK(Page.View() == View);
	CHECK(Shown.Value(0) == "Fei");
	CHECK(Shown.Value(1).empty());
	CHECK(Shown.Value(2) == Text::Failed);
	CHECK(Shown.Rows()[2].Help == OptionsText::Fill(Text::RefusedHelp));

	REQUIRE(Page.Activate(2));
	CHECK(Page.TypingRow() == 1);
	Shown.Typing.Add("Slam");
	Page.Refresh(1);
	Shown.Keys.Press("Enter");
	Page.Refresh(1);
	Shown.Achievements.Now = {EAchievementsState::SignedOut, ESignInProblem::Unreachable};
	CHECK(Page.Refresh(2));
	CHECK(Shown.Rows()[2].Help == OptionsText::Fill(Text::UnreachableHelp));
	// The password is still there for another try.
	REQUIRE(Page.Activate(2));
	CHECK(Shown.Achievements.SignedInWith.second == "Slam");
	Shown.Achievements.Now = {EAchievementsState::Loading, ESignInProblem::None, "Fei"};
	CHECK(Page.Refresh(2));
	CHECK(Page.View() != View);
	REQUIRE(Shown.Rows().size() == 4);
	CHECK(Shown.Value(0) == Text::Loading);
	CHECK_FALSE(Page.Activate(0));
	CHECK(Shown.Rows()[3].Help == OptionsText::Fill(Text::SignOut.Help, {"Fei"}));

	Shown.Achievements.Now = {EAchievementsState::UnknownDisc, ESignInProblem::None, "Fei"};
	CHECK(Page.Refresh(0));
	CHECK(Shown.Value(0) == Text::NotSupported);
	Shown.Achievements.Now = {EAchievementsState::Unreachable, ESignInProblem::None, "Fei"};
	CHECK(Page.Refresh(0));
	CHECK(Shown.Value(0) == Text::Offline);
	CHECK_FALSE(Page.Refresh(0));
}

TEST_CASE("A sign-in kept from before that no longer holds asks for the password of the same name", "[Menu][Achievements]")
{
	Testing::FMenuAchievements Achievements;
	FPlayerTyping Typing;
	Testing::FPressedKeys Keys;
	const FPlayerSettings Settings;
	Achievements.Now = {EAchievementsState::SigningIn, ESignInProblem::None, "Fei"};
	FMenuAchievementsPage Page(Achievements, Typing, Keys);
	CHECK(Page.Rows(Settings).size() == 4);
	Achievements.Now = {EAchievementsState::SignedOut, ESignInProblem::Refused};
	CHECK(Page.Refresh(0));
	REQUIRE(Page.Rows(Settings).size() == 3);
	CHECK(Page.Rows(Settings)[0].Value == "Fei");
	CHECK(Page.Rows(Settings)[2].Help == OptionsText::Fill(Text::ExpiredHelp));
}

TEST_CASE("The list has the achievements to unlock first, and a long help takes turns", "[Menu][Achievements]")
{
	FShownPage Shown;
	FMenuAchievementsPage& Page = Shown.Page;
	Shown.Achievements.Now = {EAchievementsState::Ready, ESignInProblem::None, "Fei", 1, 3};
	Page.Refresh(0);
	CHECK(Shown.Value(0) == "1 / 3");
	REQUIRE(Page.Activate(0));
	CHECK(Page.Page() == EAchievementsPage::List);
	const std::vector<FSettingsRow> Rows = Shown.Rows();
	REQUIRE(Rows.size() == 5);
	CHECK(Rows[0].bHeading);
	CHECK(Rows[0].Label == "Locked (2)");
	CHECK(Rows[0].Value == Text::Points);
	CHECK(Rows[1].Label == "Fists of Fury");
	CHECK(Rows[1].Value == "5");
	CHECK(Rows[1].Help == std::array<std::string, 3>{"Win a battle.", "Progress: 3/10", ""});
	CHECK(Rows[2].Label == "Guns Don't Kill People, Pe..");
	CHECK(Rows[2].Help[0] == "Guns Don't Kill People,");
	CHECK(Rows[2].Help[1] == "People Kill People");
	CHECK(Rows[3].bHeading);
	CHECK(Rows[3].Label == "Unlocked (1)");
	CHECK(Rows[4].Label == "Lahan");
	CHECK_FALSE(Page.Activate(1));
	CHECK(Page.IsPictureDimmed(1));
	CHECK_FALSE(Page.IsPictureDimmed(4));
	CHECK(Page.Picture(0) == nullptr);

	// A long one takes three turns of four seconds each, then starts again.
	const auto Turned = [&](int32 Row)
	{
		int32 Frames = 1;
		for (; !Page.Refresh(Row) && Frames < 1000; ++Frames)
		{
		}
		return Frames;
	};
	CHECK(Turned(2) == 240);
	const std::array<std::string, 3> Later = Shown.Rows()[2].Help;
	CHECK(Later != Rows[2].Help);
	CHECK(Turned(2) == 240);
	CHECK(Shown.Rows()[2].Help == std::array<std::string, 3>{"party.", "", ""});
	CHECK(Turned(2) == 240);
	CHECK(Shown.Rows()[2].Help == Rows[2].Help);
	CHECK(Turned(1) == 1000);
	Page.CursorMoved();
	CHECK(Shown.Rows()[2].Help == Rows[2].Help);

	// Away from the service, the list goes with it; Cancel leaves it otherwise.
	REQUIRE(Page.Back());
	CHECK_FALSE(Page.Back());
	REQUIRE(Page.Activate(0));
	Shown.Achievements.Now.State = EAchievementsState::Unreachable;
	CHECK(Page.Refresh(1));
	CHECK(Page.Page() == EAchievementsPage::Account);
}

TEST_CASE("Typing ends with the page", "[Menu][Achievements]")
{
	Testing::FMenuAchievements Achievements;
	FPlayerTyping Typing;
	Testing::FPressedKeys Keys;
	{
		FMenuAchievementsPage Page(Achievements, Typing, Keys);
		REQUIRE(Page.Activate(0));
		REQUIRE(Typing.IsAsked());
	}
	CHECK_FALSE(Typing.IsAsked());
	CHECK_FALSE(Keys.bListening);
}
