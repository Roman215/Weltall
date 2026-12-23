#pragma once

#include "Foundation/Types.h"

namespace Weltall
{
	/** Fixes of the battle events' broken effects: each is on unless the original's behavior is asked for. */
	struct FBattleEventOptions
	{
		/**
		 * A start-and-wait (04, 05) starts the named actor's script unless it was that actor's the running actor
		 * last started; the original judges by the script's number alone, so after a start of the same number
		 * on another actor it starts nothing and waits on nothing.
		 */
		bool bWaitedStartNamesActor = true;
		/**
		 * An event battle lost without its defeat scripted ends as any lost battle (the mode's result Lost);
		 * the original sorts that end by a stale value, which from the field matches no end: the mode's
		 * result stays as the last program left it.
		 */
		bool bUnscriptedDefeatIsLost = true;
		/**
		 * A move the event waits on (23) that the battle's next action cuts off has ended, and the instruction that began it
		 * takes the end of a move which outlasts its scene. In the original a move cut off never ends, so the next scene that
		 * waits on the same combatant waits for good (Chu-Chu's after Achtzehn, once she attacks before her second gesture is
		 * over), and one that ends between two scenes passes for the next scene's first. No row: off, a battle can only hang.
		 */
		bool bMovesOutlastScenes = true;
		/**
		 * The arrow under a message that waits for the button is the lists' cursor turned a quarter, to point down in its own
		 * shape. The original swaps two corners of the cursor's quad instead, which mirrors the picture across its diagonal
		 * and squeezes it into the standing cursor's narrow box.
		 */
		bool bMessageArrowTurned = true;

		/** Every fix off: the original's behavior throughout. */
		static constexpr FBattleEventOptions Original()
		{
			FBattleEventOptions Options;
			Options.bWaitedStartNamesActor = false;
			Options.bUnscriptedDefeatIsLost = false;
			Options.bMovesOutlastScenes = false;
			Options.bMessageArrowTurned = false;
			return Options;
		}
	};
}
