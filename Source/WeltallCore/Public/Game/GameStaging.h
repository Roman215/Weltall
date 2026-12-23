#pragma once

#include "Foundation/Types.h"

#include <array>
#include <optional>

namespace Weltall
{
	class FGameLoop;
	class FGameSession;
	class FGameState;

	// For the tools and tests that stage a scene: what a script, an encounter or the player's play would bring about, asked
	// of a running game before its next frame.

	/** A menu the running field opens at its next quiet tick, as its scripts ask for one; false without a field. */
	WELTALLCORE_API bool RequestMenu(FGameLoop* Loop, uint8 Mode, uint8 Parameter);

	/** A battle of the map's formation that the running field starts as a script asks for one; false without a field. */
	WELTALLCORE_API bool RequestBattle(FGameLoop* Loop, uint8 Formation, uint8 Kind);

	/** The world map entered from the running field as a script leaves for it (FGameState::SetWorldMapPlace); false without a field. */
	WELTALLCORE_API bool RequestWorldMap(FGameLoop* Loop, FGameState& State, uint16 Place, uint16 Entrance, uint16 CameraYaw, uint16 Scene);

	/** The arena's match of these six bytes, which the running field starts as a script asks for one; false without a field. */
	WELTALLCORE_API bool RequestArena(FGameLoop* Loop, const std::array<uint8, 6>& Match);

	/**
	 * A chapter's card begun now, as the player's first control in the chapter begins it, or the card of the expanded
	 * second disc's subtitle of first value Subtitle inside it (0: none).
	 */
	WELTALLCORE_API void ShowChapterCard(FGameSession& Session, int32 Chapter, int32 Subtitle = 0);

	/**
	 * How many glyphs the message shows that waits for the player's confirm button (a field message's page, a battle
	 * event's); unset while none waits.
	 */
	WELTALLCORE_API std::optional<int32> WaitingMessageGlyphs(const FGameLoop* Loop);
}
