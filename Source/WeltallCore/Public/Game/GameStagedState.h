#pragma once

#include "Foundation/Types.h"

#include <array>
#include <optional>
#include <utility>
#include <vector>

namespace Weltall
{
	class FGameLoop;
	class FGameState;

	// For the tools and tests that stage a scene (GameStaging.h): states of the game a player's hours would bring about.

	/**
	 * A state that fills every menu: everyone the gear shop can offer at once (all but the second Citan
	 * and the grown Emeralda) joined, Fei, Elly and Citan in the party and hurt, gold, items, weapons,
	 * accessories, gear parts and gear weapons in the inventory, Deathblows and abilities learned and
	 * under way, Weltall damaged and short of fuel.
	 */
	WELTALLCORE_API void MakeFullState(FGameState& State);

	/** Every character's AP a turn. */
	WELTALLCORE_API void SetTurnAp(FGameState& State, uint8 Ap);

	/** Every character a point from death: a battle soon lost. */
	WELTALLCORE_API void SetNearDeath(FGameState& State);

	/** Every character a point of experience from the next level, and Elly's abilities to learn again: a result screen with its level-ups. */
	WELTALLCORE_API void SetNearNextLevel(FGameState& State);

	/**
	 * Every character and gear far stronger than the story's battles ask for, as the story sweep makes them: full points
	 * at their caps, attack, defense and ether well above any enemy's, a gear's armor, output and fuel likewise, and
	 * every Ether, gear attack and Special learned.
	 */
	WELTALLCORE_API void MakeMightyParty(FGameState& State);

	/** A party in place of the one the game has; what is left empty stays as the state has it. */
	struct FStagedParty
	{
		std::optional<std::array<uint8, 3>> Members;
		/** Per slot of the party, whether the member rides its gear. */
		std::vector<uint8> Ride;
		/** Characters, each with the gear it is given, as a story script gives one. */
		std::vector<std::pair<uint8, uint8>> Gears;
		/** The characters switched to their other look (FCharacterLooks). */
		std::vector<uint8> Looks;

		WELTALLCORE_API void Apply(FGameState& State) const;

		/** The running field given the party too, which it writes back every frame: what a battle it starts takes. */
		WELTALLCORE_API void Apply(FGameState& State, FGameLoop* Loop) const;
	};
}
