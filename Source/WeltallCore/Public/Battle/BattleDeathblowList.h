#pragma once

#include "Foundation/Types.h"
#include "Game/CharacterSkills.h"

#include <array>
#include <span>
#include <vector>

namespace Weltall
{
	class FMesNameTables;
	struct FBattleContext;

	/** A Deathblow as a member's list shows it: how it is performed once learned, how far it is while it is being learned. */
	struct FListedDeathblow
	{
		enum class EState : uint8
		{
			/** Less than half learned: the list keeps its row empty, as the Skills screen does. */
			Hidden,
			Learning,
			Learned,
		};

		EState State = EState::Hidden;
		/** Its name in the game's codes. */
		std::vector<uint8> Name;
		/** The attack buttons that perform it, in order (0 Fierce, 2 Weak, 3 Strong), once learned. */
		std::vector<uint8> Presses;
		/** Its AP, once learned; 0 for the upper tier, which takes all seven. */
		int32 ApCost = 0;
		/** How much of it is learned while it is being learned, the practice of this battle counted. */
		uint32 Percent = 0;
	};

	/** The Deathblows of a member of the battle's party. */
	struct FMemberDeathblows
	{
		uint8 Slot = 0;
		uint8 Character = 0;
		std::array<FListedDeathblow, CharacterSkills::DeathblowCount> Deathblows;
	};

	/** The name a Deathblow of the party's member in Slot has: the character's, as their looks have them drawn, or Id's own as he fights on foot. */
	WELTALLCORE_API std::span<const uint8> DeathblowName(const FBattleContext& Battle, const FMesNameTables& Names, uint8 Slot, uint8 Deathblow);

	/** Every member's Deathblows as they stand in the battle, in the party's order; those with none (Chu-Chu, Maria) left out unless nobody has any. */
	WELTALLCORE_API std::vector<FMemberDeathblows> ListDeathblows(const FBattleContext& Battle, const FMesNameTables& Names);
}
