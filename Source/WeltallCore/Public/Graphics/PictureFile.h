#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/Texture.h"

#include <span>
#include <string_view>

namespace Weltall
{
	/**
	 * A picture as RGBA, whichever of these its bytes are: PNG, JPEG, BMP, TGA, lossless WebP or Xenogears HD's BC7
	 * (ReadBc7Picture, its alpha the kinds of its pixels). One of more than MostPixels is refused.
	 */
	WELTALLCORE_API TResult<FImageRgba8> ReadPictureFile(std::span<const uint8> File, int64 MostPixels);

	/** Whether files with this extension, in lower case and without its dot, are pictures ReadPictureFile reads. */
	WELTALLCORE_API bool IsPictureExtension(std::string_view Extension);
}
