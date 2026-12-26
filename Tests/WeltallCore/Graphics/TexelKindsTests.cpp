#include "Graphics/TexelKinds.h"
#include "Graphics/TextureRegion.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

namespace
{
	constexpr uint16 Semi = 0x8000;
	constexpr uint16 Red = 0x001F;

	/** A 4-bit page at (0, 0) and its CLUT at (0, 256): Colors as the CLUT's sixteen. */
	struct FIndexedPage
	{
		FVram Vram;
		FTexturePage Page{0, 0, ETextureDepth::Indexed4, EBlendMode::Add};
		FClutPosition Clut{0, 256};

		explicit FIndexedPage(std::vector<uint16> Colors)
		{
			Colors.resize(16);
			Vram.Upload({{0, 256, 16, 1}, Colors});
		}

		/** Texel (U, V) given an index: four to a unit. */
		void SetIndex(int32 U, int32 V, uint16 Index)
		{
			const uint16 Unit = static_cast<uint16>((Vram.At(U / 4, V) & ~(0xF << (U % 4 * 4))) | Index << (U % 4 * 4));
			Vram.Upload({{static_cast<int16>(U / 4), static_cast<int16>(V), 1, 1}, {Unit}});
		}

		uint8 Kinds(FTexelRect Rect, int32 Margin = 0, bool bClutOnly = false) const
		{
			return TexelKindsWithin(Vram, Page, Clut, Rect, Margin, bClutOnly);
		}
	};
}

TEST_CASE("A texel's colour gives its kind as the GPU draws it", "[Graphics]")
{
	CHECK(TexelKindOf(0) == TexelKinds::Transparent);
	CHECK(TexelKindOf(Red) == TexelKinds::Plain);
	CHECK(TexelKindOf(Red | Semi) == TexelKinds::SemiTransparent);
	// Black with the flag set is not transparent: it blends.
	CHECK(TexelKindOf(Semi) == TexelKinds::SemiTransparent);
}

TEST_CASE("A CLUT of one kind of colour tells the kinds of every texel read through it", "[Graphics]")
{
	std::vector<uint16> Streaks(16, Semi | 0x3DEF);
	const FIndexedPage Rain(Streaks);
	CHECK(Rain.Kinds({0, 0, 63, 63}) == TexelKinds::SemiTransparent);
	CHECK(Rain.Kinds({0, 0, 63, 63}, 0, true) == TexelKinds::SemiTransparent);
	const FIndexedPage Solid(std::vector<uint16>(16, Red));
	CHECK(Solid.Kinds({0, 0, 255, 255}) == TexelKinds::Plain);
	const FIndexedPage Empty({});
	CHECK(Empty.Kinds({0, 0, 15, 15}) == TexelKinds::Transparent);
}

TEST_CASE("A CLUT of several kinds tells them by the indices the texels use", "[Graphics]")
{
	FIndexedPage Mixed({0, Red, Red | Semi});
	// Every texel is index 0 (transparent) until set.
	CHECK(Mixed.Kinds({0, 0, 7, 7}) == TexelKinds::Transparent);
	Mixed.SetIndex(3, 3, 2);
	CHECK(Mixed.Kinds({0, 0, 7, 7}) == (TexelKinds::Transparent | TexelKinds::SemiTransparent));
	CHECK(Mixed.Kinds({3, 3, 3, 3}) == TexelKinds::SemiTransparent);
	Mixed.SetIndex(9, 3, 1);
	CHECK(Mixed.Kinds({0, 0, 7, 7}) == (TexelKinds::Transparent | TexelKinds::SemiTransparent));
	CHECK(Mixed.Kinds({9, 3, 9, 3}) == TexelKinds::Plain);
	// An upscaling may take an index from beside the texels: the margin reaches it.
	CHECK(Mixed.Kinds({2, 2, 7, 7}, 2) == TexelKinds::Any);
	CHECK(Mixed.Kinds({0, 0, 9, 7}) == TexelKinds::Any);
	// A margin past the page, or a window's wrapping texels, can tell only by the CLUT.
	CHECK(Mixed.Kinds({0, 0, 7, 7}, 1) == TexelKinds::Any);
	CHECK(Mixed.Kinds({2, 2, 4, 4}, 0, true) == TexelKinds::Any);
}

TEST_CASE("A 15-bit page's kinds are its texels' own", "[Graphics]")
{
	FVram Vram;
	const FTexturePage Page{64, 0, ETextureDepth::Direct15, EBlendMode::Average};
	Vram.Upload({{64 + 4, 4, 2, 1}, {Red | Semi, Semi}});
	CHECK(TexelKindsWithin(Vram, Page, {}, {0, 0, 3, 3}, 0) == TexelKinds::Transparent);
	CHECK(TexelKindsWithin(Vram, Page, {}, {4, 4, 5, 4}, 0) == TexelKinds::SemiTransparent);
	CHECK(TexelKindsWithin(Vram, Page, {}, {4, 4, 7, 7}, 0) == (TexelKinds::Transparent | TexelKinds::SemiTransparent));
	Vram.Upload({{64 + 7, 7, 1, 1}, {Red}});
	CHECK(TexelKindsWithin(Vram, Page, {}, {4, 4, 7, 7}, 0) == TexelKinds::Any);
	CHECK(TexelKindsWithin(Vram, Page, {}, {4, 4, 7, 7}, 0, true) == TexelKinds::Any);
}

TEST_CASE("Where pictures stand for the texels, the kinds are theirs, and answers given before they did are outdated", "[Graphics]")
{
	struct FPictures final : IReplacedTexels
	{
		uint64 Set() const override { return Number; }
		uint8 KindsWithin(uint32 InView, const FTexelRect& Rect, bool bInFiltered, uint8 Original) const override
		{
			View = InView;
			bFiltered = bInFiltered;
			return Rect.LastU < 16 ? Kinds : Original;
		}

		uint64 Number = 0;
		uint8 Kinds = 0;
		mutable uint32 View = 0;
		mutable bool bFiltered = false;
	};
	const FIndexedPage Rain(std::vector<uint16>(16, Semi | 0x7FFF));
	const uint32 View = PackTextureView(Rain.Page, Rain.Clut);
	FPictures Pictures;
	FTexelKindCache Cache;
	Cache.Follow(Rain.Vram, &Pictures);
	CHECK(Cache.Kinds(View, {0, 0, 15, 15}, 0, false) == TexelKinds::SemiTransparent);
	CHECK(Cache.Kinds(View, {16, 0, 31, 15}, 0, false) == TexelKinds::SemiTransparent);
	CHECK_FALSE(Cache.IsOutdated());

	// Pictures of the same kinds change no answer; with holes they do, once.
	Pictures.Number = 1;
	Pictures.Kinds = TexelKinds::SemiTransparent;
	CHECK_FALSE(Cache.IsOutdated());
	CHECK(Pictures.View == View);
	Pictures.Number = 2;
	Pictures.Kinds = TexelKinds::SemiTransparent | TexelKinds::Transparent;
	CHECK(Cache.IsOutdated());
	CHECK_FALSE(Cache.IsOutdated());
	Cache.Follow(Rain.Vram, &Pictures);
	CHECK(Cache.Kinds(View, {0, 0, 15, 15}, 0, false) == Pictures.Kinds);
	CHECK(Cache.Kinds(View, {16, 0, 31, 15}, 0, false) == TexelKinds::SemiTransparent);
	CHECK_FALSE(Pictures.bFiltered);
	CHECK(Cache.Kinds(View, {0, 0, 15, 15}, 0, false, true) == Pictures.Kinds);
	CHECK(Pictures.bFiltered);

	// Only what was asked since the pictures last changed counts, and a window's texels may be any of the page's.
	Pictures.Number = 3;
	Cache.Follow(Rain.Vram, &Pictures);
	CHECK(Cache.Kinds(View, {0, 0, 15, 15}, 0, true) == TexelKinds::SemiTransparent);
	Pictures.Number = 4;
	Pictures.Kinds = TexelKinds::Plain;
	CHECK_FALSE(Cache.IsOutdated());
	Pictures.Number = 0;
	Cache.Follow(Rain.Vram, &Pictures);
	CHECK(Cache.Kinds(View, {0, 0, 15, 15}, 0, false) == TexelKinds::SemiTransparent);
}

TEST_CASE("What is asked again is looked up once while nothing changes, and anew once VRAM or the pictures do", "[Graphics]")
{
	struct FPictures final : IReplacedTexels
	{
		uint64 Set() const override { return Number; }
		uint8 KindsWithin(uint32, const FTexelRect&, bool, uint8) const override
		{
			++Lookups;
			return Kinds;
		}

		uint64 Number = 1;
		uint8 Kinds = TexelKinds::Plain;
		mutable int32 Lookups = 0;
	};
	constexpr FTexelRect Rect{0, 0, 15, 15};
	FIndexedPage Rain(std::vector<uint16>(16, Semi | 0x7FFF));
	const uint32 View = PackTextureView(Rain.Page, Rain.Clut);
	FPictures Pictures;
	FTexelKindCache Cache;
	const auto Draw = [&](const FTexelRect& Texels)
	{
		Cache.Follow(Rain.Vram, &Pictures);
		return Cache.Kinds(View, Texels, 0, false);
	};
	CHECK(Draw(Rect) == TexelKinds::Plain);
	CHECK(Draw(Rect) == TexelKinds::Plain);
	CHECK(Pictures.Lookups == 1);
	CHECK(Draw({0, 0, 7, 7}) == TexelKinds::Plain);
	CHECK(Pictures.Lookups == 2);

	// Pictures bound after it was asked make its answer another, though nothing was looked up in this frame.
	CHECK(Draw(Rect) == TexelKinds::Plain);
	Pictures.Number = 2;
	Pictures.Kinds = TexelKinds::Transparent;
	CHECK(Cache.IsOutdated());
	CHECK(Draw(Rect) == TexelKinds::Transparent);

	Pictures.Number = 0;
	CHECK(Draw(Rect) == TexelKinds::SemiTransparent);
	Rain.Vram.Upload({{0, 256, 1, 1}, {Red}});
	CHECK(Draw(Rect) == TexelKinds::Plain);
}

TEST_CASE("A scene's own polygons are answered by their numbers, whatever each has asked before", "[Graphics]")
{
	FIndexedPage Mixed({0, Red});
	Mixed.SetIndex(3, 0, 1);
	const uint32 View = PackTextureView(Mixed.Page, Mixed.Clut);
	FTexelKindCache Cache;
	constexpr FTexelRect Hole{0, 0, 2, 0};
	constexpr FTexelRect Whole{3, 0, 3, 0};
	for (int32 Frame = 0; Frame < 3; ++Frame)
	{
		Cache.Follow(Mixed.Vram);
		// Polygon 700 asks for the one and the other by turns; numbers past any scene's are answered as those without one.
		const bool bOdd = Frame % 2 != 0;
		CHECK(Cache.Kinds(View, Hole, 0, false, false, 0) == TexelKinds::Transparent);
		CHECK(Cache.Kinds(View, bOdd ? Whole : Hole, 0, false, false, 700) == (bOdd ? TexelKinds::Plain : TexelKinds::Transparent));
		CHECK(Cache.Kinds(View, Whole, 0, false, false, 1) == TexelKinds::Plain);
		CHECK(Cache.Kinds(View, Whole, 0, false, false, 0x7FFFFFFF) == TexelKinds::Plain);
	}
	Mixed.Vram.Upload({{static_cast<int16>(Mixed.Clut.X + 1), static_cast<int16>(Mixed.Clut.Y), 1, 1}, {Semi}});
	Cache.Follow(Mixed.Vram);
	CHECK(Cache.Kinds(View, Hole, 0, false, false, 0) == TexelKinds::Transparent);
	CHECK(Cache.Kinds(View, Whole, 0, false, false, 1) == TexelKinds::SemiTransparent);
}

TEST_CASE("An answer holds while VRAM is written elsewhere than under its texels and colours", "[Graphics]")
{
	struct FPictures final : IReplacedTexels
	{
		uint64 Set() const override { return 1; }
		uint8 KindsWithin(uint32, const FTexelRect&, bool, uint8 Original) const override
		{
			++Lookups;
			return Original;
		}

		mutable int32 Lookups = 0;
	};
	FVram Vram;
	FPictures Pictures;
	FTexelKindCache Cache;
	const auto IsLookedUpAfter = [&](uint32 View, const FTexelRect& Rect, int32 Margin, bool bClutOnly, const FVramRect& Written)
	{
		const auto Draw = [&]()
		{
			Cache.Follow(Vram, &Pictures);
			Cache.Kinds(View, Rect, Margin, bClutOnly);
			return Pictures.Lookups;
		};
		const int32 Before = Draw();
		const FVramImage Image{Written, std::vector<uint16>(static_cast<std::size_t>(Written.Width) * static_cast<std::size_t>(Written.Height), Red)};
		if (Written.Y < FVram::Height)
		{
			Vram.Upload(Image);
		}
		else
		{
			Vram.UploadToPortRows({{Written.X, static_cast<int16>(Written.Y - FVram::Height), Written.Width, Written.Height}, Image.Units});
		}
		return Draw() != Before;
	};
	// Its texels lie in units 16 to 23 and its colours in 0 to 15 of row 256.
	const uint32 View = PackTextureView({0, 0, ETextureDepth::Indexed4, EBlendMode::Add}, {0, 256});
	constexpr FTexelRect Rect{64, 8, 95, 39};
	CHECK_FALSE(IsLookedUpAfter(View, Rect, 0, false, {512, 0, 64, 64}));
	CHECK_FALSE(IsLookedUpAfter(View, Rect, 0, false, {32, 0, 16, 64}));
	CHECK_FALSE(IsLookedUpAfter(View, Rect, 0, false, {16, 40, 16, 8}));
	CHECK_FALSE(IsLookedUpAfter(View, Rect, 0, false, {0, 8, 16, 8}));
	CHECK(IsLookedUpAfter(View, Rect, 0, false, {23, 39, 1, 1}));
	CHECK(IsLookedUpAfter(View, Rect, 0, false, {15, 256, 1, 1}));
	// What an upscaling reaches beside them counts, and of a window's texels only the colours.
	CHECK(IsLookedUpAfter(View, Rect, 1, false, {0, 0, 16, 8}));
	CHECK_FALSE(IsLookedUpAfter(View, Rect, 0, true, {23, 39, 1, 1}));
	CHECK(IsLookedUpAfter(View, Rect, 0, true, {0, 256, 1, 1}));
	// A page at VRAM's right edge goes on at its left, and the port's rows are looked up after every upload.
	const uint32 AtEdge = PackTextureView({960, 0, ETextureDepth::Indexed8, EBlendMode::Add}, {0, 256});
	CHECK(IsLookedUpAfter(AtEdge, {200, 0, 207, 7}, 0, false, {36, 0, 1, 1}));
	CHECK_FALSE(IsLookedUpAfter(AtEdge, {200, 0, 207, 7}, 0, false, {960, 0, 32, 8}));
	const uint32 InPortRows = PackTextureView({0, FVram::Height, ETextureDepth::Direct15, EBlendMode::Add}, {});
	CHECK(IsLookedUpAfter(InPortRows, {0, 0, 7, 7}, 0, false, {0, FVram::Height, 8, 8}));

	// Not asked for a while, it is looked up again whatever was written since the last time.
	Cache.Follow(Vram, &Pictures);
	Cache.Kinds(View, Rect, 0, false);
	for (const int16 At : {int16{16}, int16{512}})
	{
		Vram.Upload({{At, 8, 1, 1}, {Semi}});
		Cache.Follow(Vram, &Pictures);
	}
	const int32 Before = Pictures.Lookups;
	CHECK(Cache.Kinds(View, Rect, 0, false) == TexelKindsWithin(Vram, TextureViewPage(View), TextureViewClut(View), Rect, 0));
	CHECK(Pictures.Lookups == Before + 1);
}

TEST_CASE("The kinds known of a VRAM are asked again only once what they were read from changes", "[Graphics]")
{
	FIndexedPage Rain(std::vector<uint16>(16, Semi | 0x7FFF));
	const uint32 View = PackTextureView(Rain.Page, Rain.Clut);
	FTexelKindCache Cache;
	Cache.Follow(Rain.Vram);
	CHECK(Cache.Kinds(View, {0, 0, 31, 31}, 0, false) == TexelKinds::SemiTransparent);
	// A palette that changes to opaque colours (a fade's step) gives other kinds from then on, and so do the texels.
	Rain.Vram.Upload({{0, 256, 1, 1}, {Red}});
	Cache.Follow(Rain.Vram);
	CHECK(Cache.Kinds(View, {0, 0, 31, 31}, 0, false) == TexelKinds::Plain);
	Rain.SetIndex(31, 31, 1);
	Cache.Follow(Rain.Vram);
	CHECK(Cache.Kinds(View, {0, 0, 31, 31}, 0, false) == (TexelKinds::Plain | TexelKinds::SemiTransparent));
	Rain.Vram.Upload({{512, 0, 1, 1}, {Red}});
	Cache.Follow(Rain.Vram);
	CHECK(Cache.Kinds(View, {0, 0, 31, 31}, 0, false) == (TexelKinds::Plain | TexelKinds::SemiTransparent));
	// The margin and the CLUT-only question are answers of their own, and so are another VRAM's.
	FIndexedPage Mixed({0, Red, Red | Semi});
	Mixed.SetIndex(0, 0, 2);
	Mixed.SetIndex(5, 0, 1);
	const uint32 MixedView = PackTextureView(Mixed.Page, Mixed.Clut);
	Cache.Follow(Mixed.Vram);
	CHECK(Cache.Kinds(MixedView, {0, 0, 0, 0}, 0, false) == TexelKinds::SemiTransparent);
	CHECK(Cache.Kinds(MixedView, {0, 0, 0, 0}, 0, true) == TexelKinds::Any);
	CHECK(Cache.Kinds(MixedView, {2, 2, 3, 3}, 2, false) == TexelKinds::Any);
	CHECK(Cache.Kinds(MixedView, {0, 0, 0, 0}, 0, false) == TexelKinds::SemiTransparent);
}
