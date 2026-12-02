#pragma once

#include "Game/CardAnimation.h"

#include <vector>

namespace Weltall
{
	/**
	 * How long File's memory card gauge stays at each width through a save or a load, in vblanks. Before: the working
	 * message alone, before the gauge (the card's work ahead of a save's first write). Pieces: each piece's frames, the
	 * gauge 8 pixels longer with each: a load's 32 (0 to 248 wide) before it completes, a save's 31 (0 to 240) before its
	 * message closes over 248 and it completes.
	 */
	struct FCardAccessTiming
	{
		int32 Before = 0;
		std::vector<int32> Pieces;
	};

	/** The timing a setting asks for: no pieces for Off. */
	WELTALLCORE_API FCardAccessTiming CardAccessTiming(ECardAnimation Animation, bool bLoading);
}
