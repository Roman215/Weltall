#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Weltall
{
	/** The figures Fei fights with as Id: attack, defense, agility, ether, ether defense, hit, evade. */
	using FBattleIdsStats = std::array<uint8, 7>;

	/**
	 * Fei's change into Id in battle (FGameBalance::bIdsForm), the port's own: an entry of his Ether list makes him Id on
	 * foot for three of his turns, boarding then puts Id in his gear, and Weltall-2's System Id is drawn as Id's gear
	 * until its Infinity ends.
	 */
	struct FBattleIdsForm
	{
		static constexpr uint8 NoEntry = 0xFF;
		/** The turns the change lasts, on foot and in a gear's Infinity. */
		static constexpr uint8 Turns = 3;

		/** The entry of Fei's Ether list that makes him Id; NoEntry where the battle has no change. */
		uint8 Entry = NoEntry;
		/** Fei's own figures while he is Id on foot. */
		FBattleIdsStats Own{};
		/** His turns left as Id on foot. */
		uint8 TurnsLeft = 0;
		bool bOnFoot = false;
		bool bInGear = false;
		/** System Id was used: the gear changes once the turn's actions have played. */
		bool bGearChanges = false;
	};
}
