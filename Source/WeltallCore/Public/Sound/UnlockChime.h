#pragma once

#include "Foundation/Types.h"

#include <atomic>
#include <span>

namespace Weltall
{
	/**
	 * The port's own sound for an achievement unlocked: two bell notes, mixed over the game's sound and never through its
	 * driver, whose tracks the achievements' conditions read.
	 */
	class FUnlockChime
	{
	public:
		/** Game thread: heard with the next samples made, from its start. */
		WELTALLCORE_API void Play();

		/** Audio thread: its next samples added to Stereo, at Gain (8000h full). */
		WELTALLCORE_API void Mix(std::span<int16> Stereo, int32 Gain);

	private:
		std::atomic<bool> bStarts{false};
		/** The next frame of it to be heard; past its end while it is silent. */
		std::size_t Next = static_cast<std::size_t>(-1);
	};
}
