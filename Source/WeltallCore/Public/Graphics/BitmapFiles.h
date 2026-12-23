#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/Texture.h"

#include <span>

namespace Weltall
{
	WELTALLCORE_API bool IsBmp(std::span<const uint8> File);
	/**
	 * A BMP as RGBA, of 1, 4, 8, 16, 24 or 32 bits a pixel, not one packed by runs. The fourth byte of 32 bits is its alpha,
	 * though Windows says it is not used, unless it is 0 everywhere.
	 */
	WELTALLCORE_API TResult<FImageRgba8> ReadBmp(std::span<const uint8> File, int64 MostPixels);

	/** Whether File's header is one a TGA of a kind ReadTga knows would have: the format has no mark of its own. */
	WELTALLCORE_API bool IsTga(std::span<const uint8> File);
	/** A TGA as RGBA, grey, in colour or with a palette, packed by runs or not. */
	WELTALLCORE_API TResult<FImageRgba8> ReadTga(std::span<const uint8> File, int64 MostPixels);
}
