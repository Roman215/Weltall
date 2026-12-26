#pragma once

#include "Foundation/Types.h"

namespace Weltall
{
	struct FTextureModImage;

	/** The pixels a side of the squares a picture's kinds are kept for (FTextureModImage::Kinds). */
	inline constexpr int32 PictureKindsSquare = 4;

	/** Finds what kinds of texel an RGBA picture's pixels draw as. Before the picture is shared; any thread. */
	WELTALLCORE_API void FindPictureKinds(FTextureModImage& Image);

	/**
	 * The kinds of texel (TexelKinds) the pixels of a picture from the first to the last each way draw as, and those beside
	 * them in their squares: Any of a picture whose kinds were not found. Original are the kinds of the original's texels
	 * under them, which a picture without kinds of its own takes.
	 */
	WELTALLCORE_API uint8 PictureKindsWithin(const FTextureModImage& Image, int32 FirstX, int32 FirstY, int32 LastX, int32 LastY, uint8 Original);
}
