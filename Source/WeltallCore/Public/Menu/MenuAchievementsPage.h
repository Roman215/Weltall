#pragma once

#include "Foundation/Types.h"
#include "Menu/MenuAchievements.h"
#include "Menu/MenuSettingsPages.h"

#include <optional>
#include <string>
#include <vector>

namespace Weltall
{
	class IMenuKeys;
	class IMenuTyping;
	struct FPlayerSettings;

	/** The options screen's pages for the achievements: the account, and the list opened from it. */
	enum class EAchievementsPage : uint8
	{
		Account,
		List,
	};

	/**
	 * RetroAchievements in the options screen: signed out, the name and the password typed there and signed in with;
	 * signed in, how many achievements are unlocked, their list, what an unlock shows and sounds, and signing out. The
	 * list has the ones still to unlock first, each with its points; its picture stands beside its help, which takes turns
	 * where it is longer than the help's three lines.
	 *
	 * While a row is typed into, the page listens to the player's keys in place of the game's buttons: Enter goes on (from
	 * the name to the password, from there to signing in), Escape stops.
	 */
	class FMenuAchievementsPage
	{
	public:
		/** All must outlive the page. */
		WELTALLCORE_API FMenuAchievementsPage(IMenuAchievements& InAchievements, IMenuTyping& InTyping, IMenuKeys& InKeys);
		/** Typing is over with the screen. */
		WELTALLCORE_API ~FMenuAchievementsPage();
		FMenuAchievementsPage(const FMenuAchievementsPage&) = delete;
		FMenuAchievementsPage& operator=(const FMenuAchievementsPage&) = delete;

		EAchievementsPage Page() const { return Shown; }
		/** Counts the pages shown: a new one shows its rows from the top. */
		uint32 View() const { return Views; }
		WELTALLCORE_API std::string Title() const;
		WELTALLCORE_API std::vector<FSettingsRow> Rows(const FPlayerSettings& Settings) const;

		/** Left or Right on a row: its switch turned; false where nothing changed. */
		WELTALLCORE_API bool Step(int32 Row, FPlayerSettings& Settings);
		/** Confirm on a row: false where it does nothing. The page shown may change. */
		WELTALLCORE_API bool Activate(int32 Row);
		/** Cancel: the page before; false on the first. */
		WELTALLCORE_API bool Back();
		WELTALLCORE_API void CursorMoved();

		/** A frame passes, the cursor on Row: true when the rows changed, by what was typed, by RetroAchievements' answers or by the help's turn. */
		WELTALLCORE_API bool Refresh(int32 Row);

		/** The row typed into, on which the cursor stays; none while nothing is typed. */
		std::optional<int32> TypingRow() const { return Typing; }
		/** The row the cursor goes to as typing ends, and whether it was stopped rather than done. */
		int32 TypingEndedOn() const { return Cursor; }
		bool WasTypingStopped() const { return bStopped; }

		/** The picture to show beside a row's help; null for none, or none yet. */
		WELTALLCORE_API const FImageRgba8* Picture(int32 Row) const;
		/** Whether the picture is dimmed: its achievement is still to unlock. */
		WELTALLCORE_API bool IsPictureDimmed(int32 Row) const;

	private:
		void ShowPage(EAchievementsPage Page);
		void Type(int32 Row);
		void EndTyping(bool bGoOn);
		bool FollowTyping();
		bool SignIn();
		/** Signed in, or on the way there with a sign-in kept from before: the account's rows are the player's. */
		bool IsSignedIn() const;
		std::vector<FSettingsRow> AccountRows(const FPlayerSettings& Settings) const;
		std::vector<FSettingsRow> SignInRows() const;
		std::vector<FSettingsRow> ListRows() const;
		void ReadList();
		/** The achievement a row of the list shows; null for a heading. */
		const FAchievement* At(int32 Row) const;

		IMenuAchievements& Achievements;
		IMenuTyping& Keyboard;
		IMenuKeys& Keys;
		FAchievementsStatus Status;
		EAchievementsPage Shown = EAchievementsPage::Account;
		uint32 Views = 0;
		std::string Name;
		std::string Password;
		/** The page asked to sign in, and shows how that goes; and it did before, so that a sign-in refused is its own. */
		bool bAsked = false;
		bool bTried = false;
		bool bSignOutAsked = false;
		std::optional<int32> Typing;
		int32 Cursor = 0;
		bool bStopped = false;
		std::vector<FAchievement> List;
		/** The rows of the list: an achievement's place in List, none for a heading. */
		std::vector<std::optional<std::size_t>> Listed;
		/** How many turns the help of the cursor's row has taken, and the frames since the last. */
		int32 Turn = 0;
		int32 TurnFrames = 0;
	};
}
