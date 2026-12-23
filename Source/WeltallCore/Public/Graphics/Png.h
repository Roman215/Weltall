#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/Texture.h"

#include <optional>
#include <span>
#include <vector>

namespace Weltall
{
	WELTALLCORE_API bool IsPng(std::span<const uint8> File);

	struct FPngSize
	{
		int32 Width = 0;
		int32 Height = 0;
	};

	/** The size a PNG's header gives, without looking further; none where it has no header. */
	WELTALLCORE_API std::optional<FPngSize> PngSize(std::span<const uint8> File);

	/** A PNG of any kind as 8-bit RGBA, 16-bit channels rounded to 8. One of more than MostPixels is refused. */
	WELTALLCORE_API TResult<FImageRgba8> ReadPng(std::span<const uint8> File, int64 MostPixels);

	/** RGBA pixels, row by row, as a PNG file. */
	WELTALLCORE_API std::vector<uint8> WritePng(std::span<const uint8> Rgba, int32 Width, int32 Height);
}
