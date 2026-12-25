#pragma once

#include "Foundation/Types.h"

#include <string>
#include <vector>

namespace Weltall
{
	struct FImageRgba8;

	/** How far the player's achievements are from being followed. */
	enum class EAchievementsState : uint8
	{
		/** Nobody is signed in: nothing is asked of RetroAchievements. */
		SignedOut,
		SigningIn,
		/** Signed in; the game's achievements are on their way. */
		Loading,
		Ready,
		/** RetroAchievements does not know the player's disc. */
		UnknownDisc,
		/** RetroAchievements did not answer; it is asked again after a while. */
		Unreachable,
	};

	/** Why the last try to sign in failed. */
	enum class ESignInProblem : uint8
	{
		None,
		/** The name or the password was wrong, or the sign-in kept from before no longer holds. */
		Refused,
		Unreachable,
	};

	struct FAchievementsStatus
	{
		EAchievementsState State = EAchievementsState::SignedOut;
		ESignInProblem Problem = ESignInProblem::None;
		/** Whose achievements they are; empty while nobody is signed in or was before. */
		std::string Player{};
		/** How many are unlocked, of how many; both 0 until they are known. */
		int32 Unlocked = 0;
		int32 Count = 0;

		bool operator==(const FAchievementsStatus&) const = default;
	};

	/** One of the game's achievements, as RetroAchievements words it (in English). */
	struct FAchievement
	{
		std::string Title;
		std::string Description;
		int32 Points = 0;
		bool bUnlocked = false;
		/** How far the player is, "3/10" or "30%"; empty where it is not counted or done. */
		std::string Progress{};
		/** Its picture's name. */
		std::string Badge{};
	};

	/** The game's achievements at RetroAchievements, for the options screen's page and the list. */
	class IMenuAchievements
	{
	public:
		virtual ~IMenuAchievements() = default;
		virtual FAchievementsStatus Status() const = 0;
		/** Signs in, once: from then on the game signs in by itself, without the password, which it does not keep. False while it cannot ask. */
		virtual bool SignIn(const std::string& Name, const std::string& Password) = 0;
		/** Forgets the player: nothing is asked of RetroAchievements until they sign in again. */
		virtual void SignOut() = 0;
		/** The achievements as they stand now, the ones still to unlock first. */
		virtual std::vector<FAchievement> List() = 0;
		/** The picture of that name; null until it has come. */
		virtual const FImageRgba8* Badge(const std::string& Name) = 0;
	};
}
