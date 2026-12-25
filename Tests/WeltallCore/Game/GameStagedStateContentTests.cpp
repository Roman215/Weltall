#include "Game/GameSession.h"
#include "Game/GameStagedState.h"
#include "Game/GameState.h"
#include "Support/GameDiscs.h"
#include "Support/GameLoopSession.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

// The states of the game the tools stage their scenes with.

TEST_CASE("A staged state fills the menus, and a staged party takes the place of the state's", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Game = Testing::FGameLoopSession::Start(*Disc);
	FGameState& State = Game->Session->Game();
	using EPoints = FGameState::ECharacterPoints;
	MakeFullState(State);
	CHECK(State.Gold() == 123456);
	CHECK(State.Party() == std::array<uint8, 3>{0, 1, 2});
	CHECK(State.CharacterPoints(0, EPoints::Hp) < State.CharacterPoints(0, EPoints::MaxHp));
	CHECK((State.InventoryItems(0)[0] == 1 && State.InventoryCounts(0)[0] == 5));
	CHECK(*State.GearHp(0) < *State.GearMaxHp(0));

	FStagedParty Party;
	Party.Members = {0, 10, FGameState::EmptySlot};
	Party.Ride = {1, 0, 0};
	Party.Gears = {{0, 5}};
	Party.Looks = {1};
	State.SetMenuCharacters(1);
	Party.Apply(State);
	CHECK(State.Party() == *Party.Members);
	CHECK((State.MenuCharacters() == (1 | 1 << 10) && (State.JoinedCharacters() & 1 << 10) != 0));
	CHECK((State.PartySlotInGear(0) == 1 && State.PartySlotInGear(1) == 0));
	CHECK(State.CharacterGear(0) == 5);
	CHECK_FALSE(State.CharacterLooks() == FCharacterLooks());

	SetNearDeath(State);
	CHECK(State.CharacterPoints(3, EPoints::Hp) == 1);
	MakeMightyParty(State);
	CHECK((State.CharacterPoints(3, EPoints::Hp) == 999 && *State.GearMaxHp(0) == 60000));
	// Fei's eight abilities.
	CHECK((State.Block()[0x16C2] == 0 && State.Block()[0x16C3] == 0xFF));
	SetTurnAp(State, 6);
	SetNearNextLevel(State);
}
