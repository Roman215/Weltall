#include "Game/PartyChange.h"

#include "Game/GameState.h"

#include <algorithm>
#include <array>

namespace Weltall::PartyChange
{
	namespace
	{
		constexpr uint8 Fei = 0;
		/** The saved variable holding the story's progress. */
		constexpr int32 StoryVariable = 0;

		bool IsIn(uint32 Mask, uint8 Character) { return (Mask >> Character & 1) != 0; }
	}

	bool IsPlayers(const FGameState& State)
	{
		const std::array<uint8, 3> Party = State.Party();
		const uint32 Locked = State.LockedCharacters();
		return std::none_of(Party.begin(), Party.end(), [](uint8 Member) { return Member == FGameState::EmptySlot; })
			&& std::any_of(Party.begin(), Party.end(), [Locked](uint8 Member) { return IsIn(Locked, Member); });
	}

	bool Allows(const FGameState& State, uint8 Leaving, uint8 Joining)
	{
		if (Leaving == FGameState::EmptySlot || Joining == FGameState::EmptySlot)
		{
			return false;
		}
		const uint32 Free = State.JoinedCharacters() & State.MenuCharacters() & ~uint32{State.LockedCharacters()};
		if (!IsIn(Free, Leaving) || !IsIn(Free, Joining))
		{
			return false;
		}
		return IsPlayers(State) || (Joining == Fei && State.SavedEventVariable(StoryVariable) <= LastStoryWithFei);
	}
}
