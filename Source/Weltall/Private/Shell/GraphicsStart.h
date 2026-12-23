#pragma once

/**
 * The graphics API the game starts with on Windows: the player's choice, DirectX 12 until there is one. Some drivers hang
 * on DirectX 12 in the first frames, black screen and all, and the player is left to restart the computer. A start with it
 * therefore leaves a note until those frames are through; the next start that finds the note goes to DirectX 11.
 */
namespace GraphicsStart
{
	/** Tells the engine which to start; before it starts any. */
	void Choose();

	/** Whether this start went to DirectX 11 because the last never got through its first frames. */
	bool HasLeftDirectX12();

	/** The settings have DirectX 11 now, so the note is no longer needed. */
	void KeptWithSettings();

	/** The game draws a frame. */
	void CountFrame();

	/** The game ends in order, however few its frames. */
	void End();
}
