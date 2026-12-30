#pragma once

#include "Battle/BattleCommand.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Weltall
{
	class FCdImage;
	class FGameFileIndex;

	/**
	 * Id on foot as a fighter of his own, which only a disc patched with the System ID mod has: his basic attacks and
	 * Deathblows, spent by AP as anyone's are, with his sprite and attack files (FBattleSpriteFiles::IdsFighter). His
	 * Deathblows' names stand in the grown Emeralda's table on the first disc, where she never fights, and beside his
	 * commands on the second.
	 */
	struct FIdsFighter
	{
		/** The commands of a character's table that are attacks: its first. */
		static constexpr std::size_t AttackCount = 21;
		static constexpr std::size_t DeathblowCount = 10;
		/** Every Deathblow of his, whatever Fei has learned (a learned-skills word). */
		static constexpr uint16 Learned = 0xFFC0;

		std::array<FBattleCommand, AttackCount> Attacks{};
		/** His Deathblows' names in the game's codes; empty where the name tables in use have them. */
		std::array<std::vector<uint8>, DeathblowCount> Names;

		/** Whether one of his attacks plays Code by its own animation, which counts from his own effects. */
		WELTALLCORE_API bool HasEffect(uint8 Code) const;

		/**
		 * From the mod's program and Fei's command table as the disc has it, whose basic attacks and first Deathblows Id's
		 * table begins with; none where the program has no such table.
		 */
		WELTALLCORE_API static std::optional<FIdsFighter> Parse(std::span<const uint8> Program, std::span<const uint8> FeisTable);
		/** The disc's; none on one whose Fei does not become Id by a command of his own table. */
		WELTALLCORE_API static TResult<std::optional<FIdsFighter>> Load(const FCdImage& Image, const FGameFileIndex& Index, std::span<const uint8> FeisTable);
		/** Names still empty taken from Image's own name tables, for a battle whose tables in use are another mod's. */
		WELTALLCORE_API std::optional<FError> TakeNames(const FCdImage& Image, const FGameFileIndex& Index);
	};
}
