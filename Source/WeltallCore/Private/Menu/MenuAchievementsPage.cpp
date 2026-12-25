#include "Menu/MenuAchievementsPage.h"

#include "Game/PlayerSettings.h"
#include "Menu/MenuProgram.h"
#include "Menu/MenuTyping.h"
#include "Menu/OptionsText.h"

#include <algorithm>
#include <string_view>
#include <utility>

namespace Weltall
{
	namespace
	{
		namespace Text = OptionsText::Achievements;

		namespace SignInRow
		{
			enum : int32 { Name, Password, SignIn };
		}

		namespace AccountRow
		{
			enum : int32 { List, Messages, Sound, SignOut };
		}

		/** The letters of a name typed that its row shows, its end where it is longer. */
		constexpr std::size_t TypedLetters = 20;
		/** A title in the list, clear of its points. */
		constexpr int32 TitleLetters = 28;
		/** A help line beside the picture, in the message font's 4-pixel units. */
		constexpr int32 LineWidth = 57;
		constexpr std::size_t HelpLines = std::tuple_size_v<OptionsText::FHelpLines>;
		/** How long a turn of a long help stays, in the menu's frames: four seconds. */
		constexpr int32 TurnFramesShown = 240;

		FSettingsRow RowOfWords(const OptionsText::FRow& Words, std::string Value = {})
		{
			return {std::string(Words.Label), std::move(Value), OptionsText::Fill(Words.Help)};
		}

		std::string OnOff(bool bOn)
		{
			return std::string(bOn ? OptionsText::On : OptionsText::Off);
		}

		bool GoesOn(char Byte)
		{
			return (static_cast<uint8>(Byte) & 0xC0) == 0x80;
		}

		std::size_t LettersOf(std::string_view Typed)
		{
			return static_cast<std::size_t>(std::ranges::count_if(Typed, [](char Byte) { return !GoesOn(Byte); }));
		}

		/** The last letters of a name, as many as its row has room for. */
		std::string EndOf(const std::string& Typed)
		{
			std::size_t At = 0;
			for (std::size_t Over = LettersOf(Typed); Over > TypedLetters; --Over)
			{
				do
				{
					++At;
				} while (At < Typed.size() && GoesOn(Typed[At]));
			}
			return Typed.substr(At);
		}

		/** A password's letters, none of them told. */
		std::string Hidden(const std::string& Typed)
		{
			return std::string(std::min(LettersOf(Typed), TypedLetters), '.');
		}

		std::string WithoutSpaces(const std::string& Typed)
		{
			const std::size_t First = Typed.find_first_not_of(' ');
			return First == std::string::npos ? std::string() : Typed.substr(First, Typed.find_last_not_of(' ') + 1 - First);
		}

		/** What a key does to the typing; None for the letters and every other. */
		ETypingEnd EndBy(const FPressedKey& Pressed)
		{
			if (Pressed.Key == "Enter" || Pressed.Key == "Tab" || Pressed.Key == "Gamepad_FaceButton_Bottom")
			{
				return ETypingEnd::Done;
			}
			return Pressed.Key == "Escape" || Pressed.Key == "Gamepad_FaceButton_Right" ? ETypingEnd::Cancelled : ETypingEnd::None;
		}

		/** All a help says of an achievement: its title where the row had to cut it, what to do for it, and how far the player is. */
		std::vector<std::string> LinesOf(const FAchievement& One)
		{
			std::vector<std::string> Lines;
			if (OptionsText::Shorten(One.Title, TitleLetters) != One.Title)
			{
				Lines = OptionsText::BreakLines(One.Title, LineWidth);
			}
			const std::vector<std::string> Description = OptionsText::BreakLines(One.Description, LineWidth);
			Lines.insert(Lines.end(), Description.begin(), Description.end());
			if (!One.Progress.empty())
			{
				Lines.push_back(OptionsText::Fill(Text::Progress, {One.Progress}));
			}
			return Lines;
		}

		int32 TurnsOf(const std::vector<std::string>& Lines)
		{
			return std::max(static_cast<int32>((Lines.size() + HelpLines - 1) / HelpLines), 1);
		}
	}

	FMenuAchievementsPage::FMenuAchievementsPage(IMenuAchievements& InAchievements, IMenuTyping& InTyping, IMenuKeys& InKeys)
		: Achievements(InAchievements), Keyboard(InTyping), Keys(InKeys), Status(InAchievements.Status()), Name(Status.Player)
	{
	}

	FMenuAchievementsPage::~FMenuAchievementsPage()
	{
		if (Typing)
		{
			EndTyping(false);
		}
	}

	std::string FMenuAchievementsPage::Title() const
	{
		return std::string(Shown == EAchievementsPage::List ? OptionsText::Titles::Achievements : OptionsText::Titles::RetroAchievements);
	}

	std::vector<FSettingsRow> FMenuAchievementsPage::Rows(const FPlayerSettings& Settings) const
	{
		if (Shown == EAchievementsPage::List)
		{
			return ListRows();
		}
		return IsSignedIn() ? AccountRows(Settings) : SignInRows();
	}

	bool FMenuAchievementsPage::IsSignedIn() const
	{
		return Status.State != EAchievementsState::SignedOut && !(bAsked && Status.State == EAchievementsState::SigningIn);
	}

	std::vector<FSettingsRow> FMenuAchievementsPage::SignInRows() const
	{
		std::vector<FSettingsRow> Rows;
		Rows.push_back(RowOfWords(Text::Name, EndOf(Name)));
		Rows.push_back(RowOfWords(Text::Password, Hidden(Password)));
		if (Typing)
		{
			Rows[static_cast<std::size_t>(*Typing)].bTyping = true;
		}
		FSettingsRow SignIn = RowOfWords(Text::SignIn);
		if (Status.State == EAchievementsState::SigningIn)
		{
			SignIn.Value = Text::SigningIn;
		}
		else if (Status.Problem != ESignInProblem::None)
		{
			SignIn.Value = Text::Failed;
			SignIn.Help = OptionsText::Fill(Status.Problem == ESignInProblem::Unreachable ? Text::UnreachableHelp : bTried ? Text::RefusedHelp : Text::ExpiredHelp);
		}
		Rows.push_back(std::move(SignIn));
		return Rows;
	}

	std::vector<FSettingsRow> FMenuAchievementsPage::AccountRows(const FPlayerSettings& Settings) const
	{
		FSettingsRow Counted = RowOfWords(Text::List);
		switch (Status.State)
		{
		case EAchievementsState::Ready:
			Counted.Value = OptionsText::Fill(Text::Count, {std::to_string(Status.Unlocked), std::to_string(Status.Count)});
			break;
		case EAchievementsState::UnknownDisc:
			Counted.Value = Text::NotSupported;
			Counted.Help = OptionsText::Fill(Text::NotSupportedHelp);
			break;
		case EAchievementsState::Unreachable:
			Counted.Value = Text::Offline;
			Counted.Help = OptionsText::Fill(Text::OfflineHelp);
			break;
		case EAchievementsState::SigningIn:
			Counted.Value = Text::SigningIn;
			break;
		case EAchievementsState::SignedOut:
		case EAchievementsState::Loading:
			Counted.Value = Text::Loading;
			break;
		}
		std::vector<FSettingsRow> Rows;
		Rows.push_back(std::move(Counted));
		Rows.push_back(RowOfWords(Text::Messages, OnOff(Settings.bAchievementMessages)));
		Rows.push_back(RowOfWords(Text::Sound, OnOff(Settings.bAchievementSound)));
		FSettingsRow SignOut = RowOfWords(Text::SignOut);
		SignOut.Help = bSignOutAsked ? OptionsText::Fill(Text::SignOutAsked) : OptionsText::Fill(Text::SignOut.Help, {Status.Player});
		Rows.push_back(std::move(SignOut));
		return Rows;
	}

	std::vector<FSettingsRow> FMenuAchievementsPage::ListRows() const
	{
		std::vector<FSettingsRow> Rows;
		for (std::size_t Row = 0; Row < Listed.size(); ++Row)
		{
			FSettingsRow Made;
			if (const FAchievement* const One = At(static_cast<int32>(Row)))
			{
				Made.Label = OptionsText::Shorten(One->Title, TitleLetters);
				Made.Value = std::to_string(One->Points);
				const std::vector<std::string> Lines = LinesOf(*One);
				const std::size_t First = static_cast<std::size_t>(Turn % TurnsOf(Lines)) * HelpLines;
				for (std::size_t Line = First; Line < std::min(First + HelpLines, Lines.size()); ++Line)
				{
					Made.Help[Line - First] = Lines[Line];
				}
			}
			else
			{
				// A heading over the ones of its kind, the first of which stands under it.
				const bool bUnlocked = At(static_cast<int32>(Row) + 1)->bUnlocked;
				const auto Count = std::ranges::count_if(List, [bUnlocked](const FAchievement& Each) { return Each.bUnlocked == bUnlocked; });
				Made.Label = OptionsText::Fill(bUnlocked ? Text::Unlocked : Text::Locked, {std::to_string(Count)});
				Made.Value = Text::Points;
				Made.bHeading = true;
			}
			Rows.push_back(std::move(Made));
		}
		return Rows;
	}

	void FMenuAchievementsPage::ReadList()
	{
		List = Achievements.List();
		Listed.clear();
		for (std::size_t One = 0; One < List.size(); ++One)
		{
			if (One == 0 || List[One].bUnlocked != List[One - 1].bUnlocked)
			{
				Listed.push_back(std::nullopt);
			}
			Listed.push_back(One);
		}
	}

	const FAchievement* FMenuAchievementsPage::At(int32 Row) const
	{
		const bool bThere = Shown == EAchievementsPage::List && Row >= 0 && Row < static_cast<int32>(Listed.size());
		const std::optional<std::size_t> One = bThere ? Listed[static_cast<std::size_t>(Row)] : std::nullopt;
		return One ? &List[*One] : nullptr;
	}

	void FMenuAchievementsPage::ShowPage(EAchievementsPage Page)
	{
		Shown = Page;
		bSignOutAsked = false;
		Turn = 0;
		TurnFrames = 0;
		++Views;
	}

	bool FMenuAchievementsPage::Step(int32 Row, FPlayerSettings& Settings)
	{
		if (Shown != EAchievementsPage::Account || !IsSignedIn())
		{
			return false;
		}
		switch (Row)
		{
		case AccountRow::Messages:
			Settings.bAchievementMessages = !Settings.bAchievementMessages;
			return true;
		case AccountRow::Sound:
			Settings.bAchievementSound = !Settings.bAchievementSound;
			return true;
		default:
			return false;
		}
	}

	bool FMenuAchievementsPage::Activate(int32 Row)
	{
		if (Shown == EAchievementsPage::List)
		{
			return false;
		}
		if (IsSignedIn())
		{
			if (Row == AccountRow::List && Status.State == EAchievementsState::Ready)
			{
				ReadList();
				ShowPage(EAchievementsPage::List);
				return true;
			}
			if (Row != AccountRow::SignOut)
			{
				return false;
			}
			if (!bSignOutAsked)
			{
				bSignOutAsked = true;
				return true;
			}
			Achievements.SignOut();
			Refresh(Row);
			return true;
		}
		if (Status.State == EAchievementsState::SigningIn)
		{
			return false;
		}
		if (Row == SignInRow::Password || (Row == SignInRow::SignIn && !Name.empty() && Password.empty()))
		{
			Type(SignInRow::Password);
			return true;
		}
		if (Row == SignInRow::Name || Name.empty())
		{
			Type(SignInRow::Name);
			return true;
		}
		return SignIn();
	}

	bool FMenuAchievementsPage::SignIn()
	{
		bTried = true;
		bAsked = Achievements.SignIn(Name, Password);
		Status = Achievements.Status();
		return bAsked;
	}

	bool FMenuAchievementsPage::Back()
	{
		if (Shown == EAchievementsPage::Account)
		{
			return false;
		}
		ShowPage(EAchievementsPage::Account);
		return true;
	}

	void FMenuAchievementsPage::CursorMoved()
	{
		bSignOutAsked = false;
		Turn = 0;
		TurnFrames = 0;
	}

	void FMenuAchievementsPage::Type(int32 Row)
	{
		const bool bSecret = Row == SignInRow::Password;
		if (bSecret)
		{
			// Nobody sees where a mistake in a password is: it is typed anew.
			Password.clear();
		}
		Typing = Row;
		Keyboard.Start(bSecret ? Password : Name, bSecret);
		Keys.Listen(true);
	}

	void FMenuAchievementsPage::EndTyping(bool bGoOn)
	{
		const int32 Row = *Typing;
		Typing.reset();
		Keyboard.Stop();
		Keys.Listen(false);
		Cursor = Row;
		bStopped = !bGoOn;
		if (Row == SignInRow::Name)
		{
			Name = WithoutSpaces(Name);
		}
		if (!bGoOn || Name.empty() || (Row == SignInRow::Password && Password.empty()))
		{
			return;
		}
		if (Row == SignInRow::Name)
		{
			Type(SignInRow::Password);
			return;
		}
		Cursor = SignInRow::SignIn;
		SignIn();
	}

	bool FMenuAchievementsPage::FollowTyping()
	{
		std::string& Typed = *Typing == SignInRow::Name ? Name : Password;
		const bool bChanged = Typed != Keyboard.Text();
		Typed = Keyboard.Text();
		ETypingEnd End = Keyboard.End();
		while (End == ETypingEnd::None)
		{
			const std::optional<FPressedKey> Pressed = Keys.TakePressed();
			if (!Pressed)
			{
				return bChanged;
			}
			End = EndBy(*Pressed);
		}
		EndTyping(End == ETypingEnd::Done);
		return true;
	}

	bool FMenuAchievementsPage::Refresh(int32 Row)
	{
		if (Typing)
		{
			return FollowTyping();
		}
		bool bChanged = false;
		if (const FAchievementsStatus Now = Achievements.Status(); Now != Status)
		{
			const bool bWasSignedIn = IsSignedIn();
			Status = Now;
			bAsked = bAsked && Status.State == EAchievementsState::SigningIn;
			if (Status.State == EAchievementsState::SignedOut && Status.Problem == ESignInProblem::Refused)
			{
				Password.clear();
			}
			if (IsSignedIn() != bWasSignedIn)
			{
				Password.clear();
				ShowPage(EAchievementsPage::Account);
			}
			else if (Shown == EAchievementsPage::List && Status.State == EAchievementsState::Ready)
			{
				ReadList();
			}
			else if (Shown == EAchievementsPage::List)
			{
				ShowPage(EAchievementsPage::Account);
			}
			bChanged = true;
		}
		if (const FAchievement* const One = At(Row); One != nullptr && ++TurnFrames >= TurnFramesShown)
		{
			TurnFrames = 0;
			if (TurnsOf(LinesOf(*One)) > 1)
			{
				++Turn;
				bChanged = true;
			}
		}
		return bChanged;
	}

	const FImageRgba8* FMenuAchievementsPage::Picture(int32 Row) const
	{
		const FAchievement* const One = At(Row);
		return One != nullptr ? Achievements.Badge(One->Badge) : nullptr;
	}

	bool FMenuAchievementsPage::IsPictureDimmed(int32 Row) const
	{
		const FAchievement* const One = At(Row);
		return One != nullptr && !One->bUnlocked;
	}
}
