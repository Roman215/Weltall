#pragma once

#include "Input/PadState.h"

namespace Weltall
{
	/** The game's two controller ports as the players' devices fill them, at a display frame. */
	struct FGamePads
	{
		/** Whether the player has a controller: the game's first pad is plugged in or pulled out. */
		bool bConnected = true;
		/** Whether the first pad's controller has a motor. */
		bool bMotor = false;
		/** Whether a second player's gamepad fills the second port; it has a motor. */
		bool bSecondConnected = false;
		/** The buttons held on it. */
		FPadState SecondHeld;
	};
}
