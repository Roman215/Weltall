#pragma once

#include "Foundation/Types.h"

namespace Weltall
{
	/** How much of a battle's experience or gold the party gets: none, a fraction of the original's, the original's, or a multiple of it. */
	enum class ERewardRate : uint8
	{
		None,
		Quarter,
		Half,
		ThreeQuarters,
		Original,
		OneAndAHalf,
		Double,
		Triple,
		Quadruple,
	};

	/** How fast practice teaches Deathblows: as in the original, twice or four times as fast, or none needed (a level is enough). */
	enum class EDeathblowPractice : uint8
	{
		Original,
		Double,
		Quadruple,
		None,
	};

	/** How often random battles come against the original: none, a quarter, half, the original's or twice. */
	enum class EEncounterRate : uint8
	{
		None,
		Quarter,
		Half,
		Original,
		Double,
	};

	/**
	 * The rules of battle, and of the menus' items and gear parts: the original's, or the rebalanced rules that rebalanced
	 * data (a patched disc's party, items and parts) is made for.
	 */
	enum class EBattleRules : uint8
	{
		Original,
		Rebalanced,
	};

	/**
	 * The rules of the Battling arena's fights: the original's, Basic (rebalanced for play against the computer) or
	 * Expert (Basic's with tweaks for two players). Gear table rows without the rebalanced fields play them with the
	 * original's numbers.
	 */
	enum class EArenaRules : uint8
	{
		Original,
		Basic,
		Expert,
	};

	/** The player's changes to the game's balance: the original's unless chosen. */
	struct FGameBalance
	{
		ERewardRate Experience = ERewardRate::Original;
		ERewardRate Gold = ERewardRate::Original;
		EEncounterRate Encounters = EEncounterRate::Original;
		bool bExplorationFastForward = false;
		/** A Deathblow needs its character's level as well as practice; off, any level will do (the 7-AP tier still waits for its story). */
		bool bDeathblowLevels = true;
		EDeathblowPractice DeathblowPractice = EDeathblowPractice::Original;
		EBattleRules BattleRules = EBattleRules::Original;
		EArenaRules ArenaRules = EArenaRules::Original;
		/** A hit does at most 9,999 damage; off, all it comes to, by the party's and the enemies' alike. */
		bool bDamageCap = true;
		/**
		 * One hit of the party's fells any enemy the story lets it beat, the party's turns come before those of the enemies
		 * that do not act first, and no random battles come.
		 */
		bool bStoryMode = false;
		/** Fei can become Id in battle (FBattleIdsForm). */
		bool bIdsForm = false;

		/** How often random battles come: the player's choice, none in story mode. */
		constexpr EEncounterRate EncounterRate() const { return bStoryMode ? EEncounterRate::None : Encounters; }

		bool operator==(const FGameBalance&) const = default;
	};

	/** What a use of an attack counts toward the Deathblows it teaches, from the original's Points. */
	constexpr uint32 PracticeGained(EDeathblowPractice Practice, uint32 Points)
	{
		return Practice == EDeathblowPractice::Double ? Points * 2 : Practice == EDeathblowPractice::Quadruple ? Points * 4 : Points;
	}

	/** Amount at Rate, rounded down; an amount past 32 bits stays at the largest. */
	WELTALLCORE_API uint32 RewardAt(uint32 Amount, ERewardRate Rate);

	/**
	 * A period of moving ticks holding a set number of encounters, lengthened or shortened so that they come at Rate:
	 * four times as long for a quarter of them, half as long (at least a tick) for twice as many. None and Original keep
	 * it: where encounters stop, their caller stops counting.
	 */
	WELTALLCORE_API int32 EncounterPeriodAt(int32 Period, EEncounterRate Rate);
}
