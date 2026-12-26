#pragma once

#include "Presentation/DisplayOptions.h"

#include <vector>

namespace AndroidDisplay
{
	/** The sizes the picture can be drawn at, in order: some lower than the screen's in its shape, then its own. */
	std::vector<Weltall::FDisplaySize> PictureSizes();

	/** Draws the picture as high as Chosen, no higher than the screen; the engine's own choice stays until there is one. */
	void DrawAt(const Weltall::FDisplaySize& Chosen);

	/** The frame rates Android's frame pacer can hold, in order, up to the screen's highest refresh rate. */
	std::vector<int32> FrameRates();

	/** Requests the highest of them that is not above Most, or of all where Most is 0. */
	void FollowRefreshRate(int32 Most);
}
