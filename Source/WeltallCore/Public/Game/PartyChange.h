#pragma once

#include "Foundation/Types.h"

namespace Weltall
{
	class FGameState;

	/**
	 * Party changes: who may be traded for whom in the Member Change the player opens during free play. The game only
	 * offers that screen where any party will do, having locked the member it needs; between those places its scenes
	 * count on the party the story made, and one whose member is away waits for them for ever.
	 */
	namespace PartyChange
	{
		/** The story's last value before it first plays without Fei. */
		inline constexpr uint16 LastStoryWithFei = 69;

		/** Whether the party is the player's to choose: full, with a member the game has locked. */
		WELTALLCORE_API bool IsPlayers(const FGameState& State);

		/**
		 * Whether Leaving may give their place to Joining. A party that is not the player's to choose stays as it is,
		 * except that Fei may come back to one that lost him to an earlier version's Party changes.
		 */
		WELTALLCORE_API bool Allows(const FGameState& State, uint8 Leaving, uint8 Joining);
	}
}
