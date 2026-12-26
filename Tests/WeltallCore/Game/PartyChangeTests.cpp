#include "Game/PartyChange.h"

#include "Game/GameState.h"

#include <catch_amalgamated.hpp>

#include <array>

using namespace Weltall;

namespace
{
	constexpr uint8 Fei = 0;
	constexpr uint8 Elly = 1;
	constexpr uint8 Citan = 2;
	constexpr uint8 Bart = 3;
	constexpr uint8 Billy = 4;
	constexpr uint8 Rico = 5;
	constexpr uint8 Nobody = FGameState::EmptySlot;

	FGameState At(uint16 Story, std::array<uint8, 3> Party, uint16 Joined, uint16 Menu, uint16 Locked)
	{
		FGameState State;
		State.SetSavedEventVariable(0, Story);
		State.SetParty(Party);
		State.SetJoinedCharacters(Joined);
		State.SetMenuCharacters(Menu);
		State.SetLockedCharacters(Locked);
		return State;
	}
}

TEST_CASE("A party the story made keeps its members during free play", "[Game]")
{
	// The game locks nobody here, as it offers no Member Change yet: its scenes wait for Fei, and for Elly.
	const FGameState Forest = At(27, {Fei, Elly, Nobody}, 0b111, 0x7FF, 0);
	CHECK_FALSE(PartyChange::IsPlayers(Forest));
	CHECK_FALSE(PartyChange::Allows(Forest, Fei, Citan));
	CHECK_FALSE(PartyChange::Allows(Forest, Elly, Citan));
	const FGameState Desert = At(60, {Fei, Bart, Citan}, 0b1101, 0x7FD, 0);
	CHECK_FALSE(PartyChange::Allows(Desert, Bart, Elly));
	const FGameState BartsOwn = At(72, {Bart, 11, Nobody}, 0b1101, 0x7FD, 0);
	CHECK_FALSE(PartyChange::Allows(BartsOwn, Bart, Fei));
	// Later pairs the story sends off alone, Fei locked among them and not.
	CHECK_FALSE(PartyChange::Allows(At(216, {Fei, Elly, Nobody}, 0x7FF, 0x7FF, 1), Elly, Citan));
	CHECK_FALSE(PartyChange::Allows(At(249, {Fei, Elly, Nobody}, 0x7FB, 0x7FF, 0), Elly, Bart));
}

TEST_CASE("Where the game hands the party over, everyone it has not locked may be traded", "[Game]")
{
	const FGameState State = At(169, {Fei, Billy, Citan}, 0x3F, 0x7DF, 1);
	CHECK(PartyChange::IsPlayers(State));
	CHECK(PartyChange::Allows(State, Billy, Elly));
	CHECK(PartyChange::Allows(State, Citan, Bart));
	CHECK_FALSE(PartyChange::Allows(State, Fei, Bart));
	CHECK_FALSE(PartyChange::Allows(State, Billy, Rico));
	CHECK_FALSE(PartyChange::Allows(State, Billy, 6));
	CHECK_FALSE(PartyChange::Allows(State, Nobody, Bart));
}

TEST_CASE("Fei may come back to an early party that lost him to a party change", "[Game]")
{
	const FGameState State = At(24, {Citan, Elly, Nobody}, 0b111, 0x7FD, 0);
	CHECK(PartyChange::Allows(State, Citan, Fei));
	CHECK_FALSE(PartyChange::Allows(State, Elly, Fei));
}
