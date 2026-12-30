#pragma once

#include "Battle/BattleIdsFormState.h"
#include "Foundation/Types.h"

#include <span>

namespace Weltall
{
	struct FBattleCombatant;
	struct FBattleCommand;
	struct FBattleContext;

	/** The rules of Fei's change into Id (FBattleIdsForm). */
	namespace BattleIdsForm
	{
		/** The story's battle with Id, whose figures Fei takes: its scene and his type there. */
		inline constexpr int32 IdsScene = 51;
		inline constexpr int32 IdsType = 0;
		/** The command of Fei's table that a disc patched with the System ID mod makes the change: Big Bang's. */
		inline constexpr int32 ModsCommand = 29;

		/** Whether Fei's ModsCommand is the mod's change. */
		WELTALLCORE_API bool IsModsChange(const FBattleCommand& Command);

		/** Id's figures from his combatant in that scene. */
		WELTALLCORE_API FBattleIdsStats StatsOf(const FBattleCombatant& Id);

		/**
		 * Gives Fei in party slot Slot the change where the player has it on or his command table (Own) already holds it,
		 * as a disc patched with the System ID mod does: there its entry is the mod's; on any other disc, and where a rebalance
		 * has taken the mod's entry (Context.IdsFighter), it is the list's first empty one, whose command is filled in Slot's table. Not for a special party, whose Fei never boards or lists.
		 */
		WELTALLCORE_API void Prepare(FBattleContext& Context, int32 Slot, std::span<const FBattleCommand> Own);

		/** Whether Entry of Slot's Ether list on foot is the change; the one the port adds, whose name and help no disc has. */
		WELTALLCORE_API bool IsEntry(const FBattleContext& Context, int32 Slot, int32 Entry);
		WELTALLCORE_API bool IsAddedEntry(const FBattleContext& Context, int32 Slot, int32 Entry);
		/** Whether Slot may change now: Fei who knows Big Bang and is not Id yet. */
		WELTALLCORE_API bool CanChange(const FBattleContext& Context, int32 Slot);

		/**
		 * Fei on foot becomes Id for his next three turns: each figure Id's where it is higher than his own, and his attacks
		 * Id's where the disc has a fighter of Id's own (FIdsFighter).
		 */
		WELTALLCORE_API void TakeForm(FBattleContext& Context, int32 Slot);

		/** The start of a turn of Slot's: a turn as Id counted, and Fei himself again once they are over. True where the show has a change to play. */
		WELTALLCORE_API bool BeginTurn(FBattleContext& Context, int32 Slot);

		/** Slot boards: Id on foot becomes Id in his gear, before the show loads it, and his figures Fei's again. */
		WELTALLCORE_API void Board(FBattleContext& Context, int32 Slot);
		/** The gear Id boarded starts in Infinity. */
		WELTALLCORE_API void FinishBoarding(FBattleContext& Context, int32 Slot);

		/** Slot's gear started Infinity by a command: System Id in a gear of Fei's. */
		WELTALLCORE_API void StartInfinity(FBattleContext& Context, int32 Slot);
		/** The turn's actions have played: Fei's gear becomes Id's where System Id was used. True where the show has the change to play. */
		WELTALLCORE_API bool TakeGearForm(FBattleContext& Context, int32 Slot);
	}
}
