#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/Texture.h"

#include <span>

namespace Weltall
{
	WELTALLCORE_API bool IsJpeg(std::span<const uint8> File);

	/**
	 * A JPEG, baseline or progressive, grey or in colour, as opaque RGBA. One of CMYK, with 12-bit channels, arithmetic coding
	 * or lossless, and one of more than MostPixels are refused; one cut short gives what it holds.
	 */
	WELTALLCORE_API TResult<FImageRgba8> ReadJpeg(std::span<const uint8> File, int64 MostPixels);
}
