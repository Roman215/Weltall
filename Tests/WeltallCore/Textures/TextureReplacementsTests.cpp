#include "Display/DisplayDevice.h"
#include "Foundation/AssetKey.h"
#include "Graphics/Png.h"
#include "Graphics/TexelKinds.h"
#include "Support/TestFolder.h"
#include "Textures/PictureKinds.h"
#include "Textures/TextureModLibrary.h"
#include "Textures/TextureReplacements.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <vector>

using namespace Weltall;
using namespace Weltall::Testing;

namespace
{
	constexpr int32 LargestTexture = 16384;
	const FReportLine Silent = [](EReport, const std::string&) {};

	std::shared_ptr<const FTextureModImage> Image(int32 Width, int32 Height)
	{
		const auto Made = std::make_shared<FTextureModImage>();
		Made->Width = Width;
		Made->Height = Height;
		Made->Rgba.resize(static_cast<std::size_t>(Width) * static_cast<std::size_t>(Height) * 4);
		return Made;
	}

	std::shared_ptr<const FTextureModImage> Blocks(int32 Width, int32 Height)
	{
		const auto Made = std::make_shared<FTextureModImage>();
		Made->bSurface = true;
		Made->Width = Width;
		Made->Height = Height;
		Made->Blocks.resize(static_cast<std::size_t>((Width + 3) / 4) * static_cast<std::size_t>((Height + 3) / 4) * 16);
		return Made;
	}

	uint32 ViewAt(int32 Clut)
	{
		return PackTextureView({64, 0, ETextureDepth::Indexed4}, {0, static_cast<uint16>(Clut)});
	}

	/** A region's flags, as the shaders read them (TextureReplacementTables.ush). */
	constexpr uint32 AllItsOwn = 2;
	constexpr uint32 FollowsColors = 4;

	uint32 FlagsOf(const FTextureReplacementUploads& Uploads, std::size_t Region)
	{
		return Uploads.Regions[Region * 2 + 1][2];
	}

	/** The region map's number the lookup gives a view, as the shaders look it up; -1 for a view it has not. */
	int32 SlotOf(const FTextureReplacementUploads& Uploads, uint32 View)
	{
		for (const auto& Entry : Uploads.Views)
		{
			if (Entry[0] == View)
			{
				return static_cast<int32>(Entry[1]);
			}
		}
		return -1;
	}
}

TEST_CASE("A picture's tiles are copied a row at a time, split where the atlas's rows end", "[textures]")
{
	// 130 x 70 pixels are three tiles by two; from tile 126 on, the first two end an atlas row of 128.
	const auto Copies = ReplacementTileCopies(*Image(130, 70), 126, 128);
	REQUIRE(Copies.size() == 3);
	CHECK(ReplacementRowBytes(*Image(130, 70)) == 130 * 4);
	const auto Is = [](const FReplacementTileCopy& Copy, int32 X, int32 Y, int32 Width, int32 Height, std::size_t Offset)
	{
		return Copy.X == X && Copy.Y == Y && Copy.Width == Width && Copy.Height == Height && Copy.Offset == Offset;
	};
	CHECK(Is(Copies[0], 126 * 64, 0, 128, 64, 0));
	CHECK(Is(Copies[1], 0, 64, 2, 64, 128 * 4));
	CHECK(Is(Copies[2], 64, 64, 130, 6, 64 * 130 * 4));

	// Blocks go in whole.
	const auto InBlocks = ReplacementTileCopies(*Blocks(66, 5), 0, 256);
	REQUIRE(InBlocks.size() == 1);
	CHECK(Is(InBlocks[0], 0, 0, 68, 8, 0));
	CHECK(ReplacementRowBytes(*Blocks(66, 5)) == 17 * 16);
}

TEST_CASE("A picture's tiles pack their rows end to end, a copy narrower than the picture too", "[textures]")
{
	// Every block of 4 bytes tells its place in the picture, so that a row read from the wrong place shows.
	const auto Numbered = [](std::vector<uint8>& Data)
	{
		for (std::size_t At = 0; At < Data.size(); ++At) Data[At] = static_cast<uint8>(At / 4 >> 8 * (At % 4));
	};
	const auto Check = [](const FTextureModImage& Picture, const std::vector<uint8>& Data, int32 Side, int32 Bytes, int32 Columns, uint32 FirstTile)
	{
		const std::vector<FReplacementTileCopy> Copies = ReplacementTileCopies(Picture, FirstTile, Columns);
		std::vector<FReplacementTileCopy> Packed = Copies;
		std::vector<uint8> Into(Data.size());
		PackReplacementTiles(Picture, Packed, std::as_writable_bytes(std::span(Into)));
		const std::size_t Pitch = static_cast<std::size_t>(ReplacementRowBytes(Picture));
		std::size_t End = 0;
		for (std::size_t Which = 0; Which < Copies.size(); ++Which)
		{
			INFO("copy " << Which);
			CHECK(Packed[Which].X == Copies[Which].X);
			CHECK(Packed[Which].Offset == End);
			const std::size_t Row = static_cast<std::size_t>(Copies[Which].Width / Side * Bytes);
			const std::size_t Rows = static_cast<std::size_t>(Copies[Which].Height / Side);
			for (std::size_t Y = 0; Y < Rows; ++Y)
			{
				const auto From = Data.begin() + static_cast<std::ptrdiff_t>(Copies[Which].Offset + Y * Pitch);
				CHECK(std::equal(From, From + static_cast<std::ptrdiff_t>(Row), Into.begin() + static_cast<std::ptrdiff_t>(Packed[Which].Offset + Y * Row)));
			}
			End += Row * Rows;
		}
		CHECK(End == Data.size());
		return Copies.size();
	};
	FTextureModImage Pixels = *Image(130, 70);
	Numbered(Pixels.Rgba);
	CHECK(Check(Pixels, Pixels.Rgba, 1, 4, 128, 126) == 3);
	FTextureModImage InBlocks = *Blocks(198, 70);
	Numbered(InBlocks.Blocks);
	CHECK(Check(InBlocks, InBlocks.Blocks, 4, 16, 256, 254) == 3);
}

TEST_CASE("A picture's kinds are its pixels' alpha's, or the original's where they are not", "[textures]")
{
	// 16 x 8 pixels: a hole at (5, 1), semi-transparent pixels in the last column, the rest opaque.
	FTextureModImage Picture = *Image(16, 8);
	const auto Alpha = [&Picture](int32 X, int32 Y) -> uint8& { return Picture.Rgba[(static_cast<std::size_t>(Y) * 16 + static_cast<std::size_t>(X)) * 4 + 3]; };
	for (int32 Y = 0; Y < 8; ++Y)
	{
		for (int32 X = 0; X < 16; ++X) Alpha(X, Y) = X == 15 ? 100 : 255;
	}
	Alpha(5, 1) = 0;
	CHECK(PictureKindsWithin(Picture, 0, 0, 0, 0, TexelKinds::Plain) == TexelKinds::Any);
	Picture.bKindsFromAlpha = true;
	FindPictureKinds(Picture);
	CHECK(PictureKindsWithin(Picture, 0, 0, 3, 7, TexelKinds::Transparent) == TexelKinds::Plain);
	CHECK(PictureKindsWithin(Picture, 4, 0, 7, 3, 0) == (TexelKinds::Plain | TexelKinds::Transparent));
	CHECK(PictureKindsWithin(Picture, 4, 4, 11, 7, 0) == TexelKinds::Plain);
	CHECK(PictureKindsWithin(Picture, 8, 4, 40, 40, 0) == (TexelKinds::Plain | TexelKinds::SemiTransparent));

	// A picture without kinds of its own: a pixel draws as the texel under it, opaque where that is a hole; below half its alpha is a hole.
	Picture.bKindsFromAlpha = false;
	FindPictureKinds(Picture);
	CHECK(PictureKindsWithin(Picture, 0, 0, 3, 3, TexelKinds::SemiTransparent) == TexelKinds::SemiTransparent);
	CHECK(PictureKindsWithin(Picture, 0, 0, 3, 3, TexelKinds::SemiTransparent | TexelKinds::Transparent) == (TexelKinds::Plain | TexelKinds::SemiTransparent));
	CHECK(PictureKindsWithin(Picture, 12, 0, 15, 3, TexelKinds::Plain) == (TexelKinds::Plain | TexelKinds::Transparent));
}

TEST_CASE("The atlas of surfaces follows what the GPU's textures hold", "[textures]")
{
	const auto Is = [](const FSurfaceAtlas& Atlas, int32 Columns, int32 MostRows, bool bBlocks, int64 MostPixels)
	{
		return Atlas.Columns == Columns && Atlas.MostRows == MostRows && Atlas.bBlocks == bBlocks && Atlas.MostPixels == MostPixels;
	};
	CHECK(Is(SurfaceAtlasFor(16384, true), 256, 256, true, 16384LL * 16384 / 4 * 3));
	CHECK(Is(SurfaceAtlasFor(32768, true), 256, 256, true, 16384LL * 16384 / 4 * 3));
	CHECK(Is(SurfaceAtlasFor(8192, true), 128, 128, true, 8192LL * 8192 / 4 * 3));
	// Pixels take four times a block's bytes, and stand for four of the pack's.
	CHECK(Is(SurfaceAtlasFor(16384, false), 128, 128, false, 16384LL * 16384 / 4 * 3));
	// One short of a power of two: the shaders count the tiles across by shifting.
	CHECK(Is(SurfaceAtlasFor(8191, false), 64, 127, false, 4096LL * 127 * 64 * 3));
	CHECK(SurfaceAtlasFor(0, true).MostPixels == 0);
}

TEST_CASE("A surface's picture lies in an atlas of its own, whatever its pixels are kept as", "[textures]")
{
	const auto Halved = std::make_shared<FTextureModImage>(*Image(128, 64));
	Halved->bSurface = true;
	for (const bool bReadsBc7 : {true, false})
	{
		FTextureReplacementTables Tables(LargestTexture, SurfaceAtlasFor(LargestTexture, bReadsBc7), Silent);
		const std::shared_ptr<const FTextureModImage> Surface = bReadsBc7 ? Blocks(256, 128) : Halved;
		const std::vector<FBoundTextureRegion> Bound{{{0x80000000, 0, 0, 256, 256}, Surface, nullptr}, {{ViewAt(480), 0, 0, 16, 16}, Image(64, 64), nullptr}};
		const FTextureReplacementUploads Uploads = Tables.Update(Bound);
		REQUIRE((Uploads.Atlases[0].Pictures.size() == 1 && Uploads.Atlases[1].Pictures.size() == 1));
		CHECK(Uploads.Atlases[1].Pictures[0].first == Surface);
		CHECK((Uploads.Atlases[1].bNew && Uploads.Atlases[1].bBlocks == bReadsBc7 && Uploads.Atlases[1].Columns == (bReadsBc7 ? 256 : 128)));
		CHECK((Uploads.Atlases[0].Columns == 128 && !Uploads.Atlases[0].bBlocks));
	}
}

TEST_CASE("Replacement tables send only what changed", "[textures]")
{
	FTextureReplacementTables Tables(LargestTexture, SurfaceAtlasFor(LargestTexture, true), Silent);
	const auto Small = Image(64, 64);
	const auto Wide = Image(128, 64);
	const auto Palette = std::make_shared<const std::vector<uint16>>(16, uint16{0x1234});
	const std::vector<FBoundTextureRegion> Bound{{{ViewAt(480), 0, 0, 16, 16}, Small, Palette}, {{ViewAt(480), 8, 0, 32, 16}, Wide, Palette}, {{ViewAt(481), 0, 0, 256, 256}, Small, nullptr}};
	const FTextureReplacementUploads First = Tables.Update(Bound);
	CHECK(First.Atlases[0].bNew);
	CHECK(First.Atlases[0].Rows == 8);
	CHECK(First.Atlases[0].OldRows == 0);
	REQUIRE(First.Atlases[0].Pictures.size() == 2);
	CHECK(First.Atlases[0].Pictures[1] == std::pair{Wide, uint32{1}});
	CHECK_FALSE(First.Atlases[1].bNew);
	CHECK(First.bNewMaps);
	CHECK(First.MapRows == 1);
	REQUIRE(First.Regions.size() == 6);
	CHECK(First.Regions[0] == std::array<uint32, 4>{0, 64u | 64u << 16, 15u << 16 | 15u << 24, 0});
	CHECK(First.Regions[2] == std::array<uint32, 4>{1, 128u | 64u << 16, 8u | 31u << 16 | 15u << 24, 1});
	CHECK(First.Regions[4][3] == 0xFFFFFFFF);
	CHECK(First.Palettes[256 + 15] == 0x1234);
	CHECK(First.Palettes[2 * 256] == 0);
	CHECK(First.bViews);
	CHECK(First.ViewCount == 2);
	const int32 Slot = SlotOf(First, ViewAt(480));
	REQUIRE(First.Maps.size() == 2);
	const auto& Map = First.Maps[First.Maps[0].first == Slot ? 0 : 1].second;
	// The first region drawn keeps its texels; the second has those past them.
	CHECK(Map[15] == 1);
	CHECK(Map[16] == 2);
	CHECK(Map[39] == 2);
	CHECK(Map[40] == 0);
	CHECK(Map[16 * 256] == 0);
	// Only a region with every texel of its rectangle may be taken for all of a polygon's.
	CHECK(FlagsOf(First, 0) == AllItsOwn);
	CHECK(FlagsOf(First, 1) == 0);
	CHECK(FlagsOf(First, 2) == AllItsOwn);

	const FTextureReplacementUploads Same = Tables.Update(Bound);
	CHECK(Same.Atlases[0].Pictures.empty());
	CHECK_FALSE(Same.Atlases[0].bNew);
	CHECK(Same.Maps.empty());
	CHECK(Same.Regions.empty());
	CHECK_FALSE(Same.bViews);

	const FTextureReplacementUploads None = Tables.Update({});
	CHECK(None.bViews);
	CHECK(None.ViewCount == 0);
	// A picture stays in the atlas after the frames that drew it, for the next that do.
	const FTextureReplacementUploads Back = Tables.Update(std::span(Bound).first(1));
	CHECK(Back.Atlases[0].Pictures.empty());
	CHECK(Back.Maps.size() == 1);
	CHECK(Back.Regions[0][0] == 0);

	// The second has its rectangle to itself once the first is gone, and shares it again when that is back.
	const FTextureReplacementUploads Alone = Tables.Update(std::span(Bound).subspan(1, 1));
	REQUIRE(Alone.Maps.size() == 1);
	CHECK(FlagsOf(Alone, Alone.Maps[0].second[16] - 1u) == AllItsOwn);
	const FTextureReplacementUploads Shared = Tables.Update(std::span(Bound).first(2));
	REQUIRE(Shared.Maps.size() == 1);
	CHECK(FlagsOf(Shared, Shared.Maps[0].second[15] - 1u) == AllItsOwn);
	CHECK(FlagsOf(Shared, Shared.Maps[0].second[16] - 1u) == 0);
}

TEST_CASE("The atlas grows for a frame's pictures, and lets go of those no frame draws", "[textures]")
{
	// 1024 pixels a side: 16 rows of tiles at most.
	FTextureReplacementTables Tables(1024, SurfaceAtlasFor(1024, true), Silent);
	std::vector<FBoundTextureRegion> Bound;
	for (int32 Number = 0; Number < 3; ++Number)
	{
		Bound.push_back({{ViewAt(480 + Number), 0, 0, 16, 16}, Image(4096, 512), nullptr});
	}
	const FTextureReplacementUploads First = Tables.Update(Bound);
	CHECK(First.Atlases[0].Rows == 16);
	CHECK(First.Atlases[0].Pictures.size() == 3);
	std::set<uint32> Tiles;
	for (const auto& [Picture, Tile] : First.Atlases[0].Pictures)
	{
		Tiles.insert(Tile);
	}
	CHECK(Tiles == std::set<uint32>{0, 512, 1024});

	// Two more fit once the first are drawn no longer; a third of a frame's own does not.
	std::vector<FBoundTextureRegion> Next;
	for (int32 Number = 0; Number < 5; ++Number)
	{
		Next.push_back({{ViewAt(490 + Number), 0, 0, 16, 16}, Image(4096, 512), nullptr});
	}
	const FTextureReplacementUploads Second = Tables.Update(Next);
	CHECK(Second.Atlases[0].Pictures.size() == 4);
	CHECK_FALSE(Second.Atlases[0].bNew);
	CHECK(Second.ViewCount == 4);
}

TEST_CASE("An animation's pictures are sent once and stay in the atlas between their turns", "[textures]")
{
	FTextureReplacementTables Tables(LargestTexture, SurfaceAtlasFor(LargestTexture, true), Silent);
	// Three phases of 512 tiles, of which the atlas's first rows hold two.
	std::vector<FBoundTextureRegion> Phases;
	for (int32 Number = 0; Number < 3; ++Number)
	{
		Phases.push_back({{ViewAt(480), 0, 0, 16, 16}, Image(4096, 512), nullptr});
	}
	std::size_t Sent = 0;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Sent += Tables.Update(std::span(Phases).subspan(static_cast<std::size_t>(Frame / 5 % 3), 1)).Atlases[0].Pictures.size();
	}
	CHECK(Sent == 3);

	// Out of use for long, they make room before the atlas grows again.
	std::vector<FBoundTextureRegion> Lasting{{{ViewAt(481), 0, 0, 16, 16}, Image(4096, 512), nullptr}};
	for (int32 Frame = 0; Frame < 1300; ++Frame)
	{
		Tables.Update(Lasting);
	}
	std::vector<FBoundTextureRegion> Next = Lasting;
	for (int32 Number = 0; Number < 3; ++Number)
	{
		Next.push_back({{ViewAt(490 + Number), 0, 0, 16, 16}, Image(4096, 512), nullptr});
	}
	const FTextureReplacementUploads Later = Tables.Update(Next);
	CHECK(Later.Atlases[0].Pictures.size() == 3);
	CHECK_FALSE(Later.Atlases[0].bNew);
	CHECK(Later.Atlases[0].Rows == 16);
}

TEST_CASE("A frame's textures take their replacements, but where rendered pictures were written", "[textures]")
{
	const FTestFolder Folder("WeltallTextureReplacements");
	FVram Vram;
	Vram.Upload({{0, 480, 16, 1}, std::vector<uint16>(16, 0x03E0)});
	Vram.Upload({{64, 0, 4, 16}, std::vector<uint16>(64, 0x1111)});
	const FTextureRegion Region{ViewAt(480), 0, 0, 16, 16};
	const std::vector<uint8> Png = WritePng(std::vector<uint8>(32 * 32 * 4, 255), 32, 32);
	Folder.Put(AssetKeyName(TextureRegionKey(Vram, Region)) + ".png", std::string(Png.begin(), Png.end()));

	FTextureModLibrary Library(Silent, {});
	FTextureReplacements Replacements(Library, LargestTexture);
	CHECK_FALSE(Replacements.Follow(Vram, std::span(&Region, 1)));
	Library.Configure({Folder.Path, true, false});
	Replacements.Follow(Vram, std::span(&Region, 1));
	Library.FinishDecodes();
	const auto Uploads = Replacements.Follow(Vram, {.Sheets = std::span(&Region, 1)});
	// Read within the first frame's wait, it was sent then.
	const auto Shown = Uploads ? Uploads->ViewCount : 1;
	CHECK(Shown == 1);
	CHECK_FALSE(Replacements.Follow(Vram, std::span(&Region, 1)));

	// What stands for the region is opaque, whatever kinds its texels have; beyond it, and for another view, those stay.
	const uint64 Set = Replacements.Set();
	CHECK(Set != 0);
	CHECK(Replacements.KindsWithin(Region.View, {4, 4, 15, 15}, false, TexelKinds::Transparent) == TexelKinds::Plain);
	CHECK(Replacements.KindsWithin(Region.View, {4, 4, 16, 15}, false, TexelKinds::Transparent) == (TexelKinds::Plain | TexelKinds::Transparent));
	CHECK(Replacements.KindsWithin(Region.View, {16, 0, 31, 15}, false, TexelKinds::SemiTransparent) == TexelKinds::SemiTransparent);
	CHECK(Replacements.KindsWithin(ViewAt(481), {4, 4, 15, 15}, false, TexelKinds::SemiTransparent) == TexelKinds::SemiTransparent);

	const FVramRect Written{64, 8, 2, 2};
	Replacements.SetExclusions(std::span(&Written, 1));
	const auto Excluded = Replacements.Follow(Vram, std::span(&Region, 1));
	REQUIRE(Excluded);
	CHECK(Excluded->ViewCount == 0);
	CHECK(Replacements.Set() == 0);
	Replacements.SetExclusions({});
	const auto Again = Replacements.Follow(Vram, std::span(&Region, 1));
	REQUIRE(Again);
	CHECK(Again->ViewCount == 1);
	const uint64 SetAgain = Replacements.Set();
	CHECK((SetAgain != 0 && SetAgain != Set));

	// Its colours are compared with the matched ones once the CLUT has moved from those, and from then on. The picture stays the same.
	CHECK(FlagsOf(*Again, 0) == AllItsOwn);
	Vram.Upload({{0, 480, 16, 1}, std::vector<uint16>(16, 0x01E0)});
	const auto Faded = Replacements.Follow(Vram, std::span(&Region, 1));
	REQUIRE(Faded);
	CHECK(FlagsOf(*Faded, 0) == (AllItsOwn | FollowsColors));
	CHECK(Replacements.Set() == SetAgain);
	Vram.Upload({{0, 480, 16, 1}, std::vector<uint16>(16, 0x00E0)});
	CHECK_FALSE(Replacements.Follow(Vram, std::span(&Region, 1)));

	// Turned off, what was bound is released once.
	Library.Configure({Folder.Path, false, false});
	const auto Released = Replacements.Follow(Vram, FDisplayTextureUses{});
	REQUIRE(Released);
	CHECK(Released->ViewCount == 0);
	CHECK(Replacements.Set() == 0);
	CHECK_FALSE(Replacements.Follow(Vram, FDisplayTextureUses{}));
}
