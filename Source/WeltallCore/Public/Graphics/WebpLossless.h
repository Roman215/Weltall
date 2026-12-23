#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/Texture.h"

#include <span>

namespace Weltall
{
	/** Whether File begins as a WebP picture does, of either kind. */
	WELTALLCORE_API bool IsWebp(std::span<const uint8> File);

	/** A lossless WebP picture (RFC 9649's VP8L) as RGBA. A lossy one, an animation and one of more than MostPixels are refused. */
	WELTALLCORE_API TResult<FImageRgba8> ReadLosslessWebp(std::span<const uint8> File, int64 MostPixels);
}
