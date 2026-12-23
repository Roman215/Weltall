#include "Graphics/PictureFile.h"

#include "Graphics/Bc7.h"
#include "Graphics/BitmapFiles.h"
#include "Graphics/Jpeg.h"
#include "Graphics/Png.h"
#include "Graphics/WebpLossless.h"

#include <algorithm>
#include <iterator>

namespace Weltall
{
	TResult<FImageRgba8> ReadPictureFile(std::span<const uint8> File, int64 MostPixels)
	{
		if (IsPng(File))
		{
			return ReadPng(File, MostPixels);
		}
		if (IsBc7File(File))
		{
			return ReadBc7Picture(File, MostPixels);
		}
		if (IsWebp(File))
		{
			return ReadLosslessWebp(File, MostPixels);
		}
		if (IsJpeg(File))
		{
			return ReadJpeg(File, MostPixels);
		}
		if (IsBmp(File))
		{
			return ReadBmp(File, MostPixels);
		}
		// Last, since a TGA is known only by its header making sense.
		return ReadTga(File, MostPixels);
	}

	bool IsPictureExtension(std::string_view Extension)
	{
		static constexpr std::string_view Read[] = {"png", "jpg", "jpeg", "bmp", "tga", "webp", "bc7"};
		return std::ranges::find(Read, Extension) != std::end(Read);
	}
}
