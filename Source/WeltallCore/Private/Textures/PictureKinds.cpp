#include "Textures/PictureKinds.h"

#include "Graphics/TexelKinds.h"
#include "Graphics/TextureRegion.h"
#include "Scene/ScenePictures.h"

#include <algorithm>

namespace Weltall
{
	namespace
	{
		/** Beside TexelKinds' bits: pixels of the original's kinds. */
		constexpr uint8 OfOriginal = 8;
		constexpr uint8 HalfAlpha = 128;

		int32 SquaresAcross(int32 Pixels)
		{
			return (Pixels + PictureKindsSquare - 1) / PictureKindsSquare;
		}

		/** As the shaders take a pixel's alpha (TextureReplacements.ush). */
		uint8 KindOfAlpha(uint8 Alpha, bool bKindsFromAlpha)
		{
			if (!bKindsFromAlpha)
			{
				return Alpha < HalfAlpha ? TexelKinds::Transparent : OfOriginal;
			}
			return Alpha == TexelKindAlpha::Transparent ? TexelKinds::Transparent : Alpha == TexelKindAlpha::Plain ? TexelKinds::Plain : TexelKinds::SemiTransparent;
		}
	}

	void FindPictureKinds(FTextureModImage& Image)
	{
		const std::size_t Pixels = static_cast<std::size_t>(Image.Width) * static_cast<std::size_t>(Image.Height);
		if (Image.Rgba.size() != Pixels * 4)
		{
			return;
		}
		const std::size_t Across = static_cast<std::size_t>(SquaresAcross(Image.Width));
		Image.Kinds.assign(Across * static_cast<std::size_t>(SquaresAcross(Image.Height)), 0);
		const uint8* Alpha = Image.Rgba.data() + 3;
		for (int32 Y = 0; Y < Image.Height; ++Y)
		{
			uint8* const Row = &Image.Kinds[static_cast<std::size_t>(Y / PictureKindsSquare) * Across];
			for (int32 X = 0; X < Image.Width; ++X, Alpha += 4)
			{
				Row[X / PictureKindsSquare] |= KindOfAlpha(*Alpha, Image.bKindsFromAlpha);
			}
		}
		Image.KindsOfAll = 0;
		for (const uint8 Kinds : Image.Kinds)
		{
			Image.KindsOfAll |= Kinds;
		}
	}

	uint8 PictureKindsWithin(const FTextureModImage& Image, int32 FirstX, int32 FirstY, int32 LastX, int32 LastY, uint8 Original)
	{
		if (Image.Kinds.empty())
		{
			return TexelKinds::Any;
		}
		const auto SquareOf = [](int32 Pixel, int32 Pixels) { return std::clamp(Pixel, 0, Pixels - 1) / PictureKindsSquare; };
		const std::size_t Across = static_cast<std::size_t>(SquaresAcross(Image.Width));
		uint8 Found = 0;
		const int32 LastRow = SquareOf(LastY, Image.Height);
		const int32 FirstColumn = SquareOf(FirstX, Image.Width);
		const int32 LastColumn = SquareOf(LastX, Image.Width);
		// Most pictures are of one kind, which their first square tells.
		for (int32 Y = SquareOf(FirstY, Image.Height); Y <= LastRow && Found != Image.KindsOfAll; ++Y)
		{
			const uint8* const Row = &Image.Kinds[static_cast<std::size_t>(Y) * Across];
			for (int32 X = FirstColumn; X <= LastColumn; ++X)
			{
				Found |= Row[X];
			}
		}
		if ((Found & OfOriginal) == 0)
		{
			return Found;
		}
		// Where the original has a hole and the picture none, it draws as a plain texel.
		const uint8 Drawn = (Original & (TexelKinds::Plain | TexelKinds::SemiTransparent)) | ((Original & TexelKinds::Transparent) != 0 ? TexelKinds::Plain : 0);
		return static_cast<uint8>((Found & TexelKinds::Any) | Drawn);
	}
}
