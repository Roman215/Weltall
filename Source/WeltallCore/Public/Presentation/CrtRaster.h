#pragma once

#include "Foundation/Types.h"
#include "Presentation/CrtLook.h"
#include "Presentation/ScreenLayout.h"

#include <optional>

namespace Weltall
{
	/**
	 * How a CRT's lines lie in a picture composed at one size (ComposedArea) and shown at another, and how large the passes'
	 * own pictures are: the lines' as wide as the composed picture, LineCount high; the glow's of cells a line square.
	 */
	struct FCrtRaster
	{
		/** The screen's rows and those the margins above and below it have room for. */
		int32 LineCount = 0;
		/** A line's height and the first one's top, in the composed picture's pixels, then in the display's. */
		float SourceLinePitch = 0.0f;
		float FirstSourceLineTop = 0.0f;
		float LinePitch = 0.0f;
		float FirstLineTop = 0.0f;
		/** The glow's cells across; it has a row of them a line. */
		int32 GlowWidth = 0;
		/** The display pixels one of the mask's triads takes. */
		int32 MaskPitch = 0;
	};

	/** Screen's lines as Look shows them over Width x Height display pixels; none where the picture has no room for a row. */
	WELTALLCORE_API std::optional<FCrtRaster> CrtRaster(const FPictureArea& Composed, int32 Width, int32 Height, const FCrtParameters& Look, FScreenSize Screen);
}
