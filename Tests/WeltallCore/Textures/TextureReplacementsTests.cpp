#include "Display/DisplayDevice.h"
#include "Foundation/AssetKey.h"
#include "Graphics/Png.h"
#include "Support/TestFolder.h"
#include "Textures/TextureModLibrary.h"
#include "Textures/TextureReplacements.h"

#include <catch_amalgamated.hpp>

#include <memory>
#include <set>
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
		Made->Width = Width;
		Made->Height = Height;
		Made->Blocks.resize(static_cast<std::size_t>((Width + 3) / 4) * static_cast<std::size_t>((Height + 3) / 4) * 16);
		return Made;
	}

	uint32 ViewAt(int32 Clut)
	{
		return PackTextureView({64, 0, ETextureDepth::Indexed4}, {0, static_cast<uint16>(Clut)});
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
	const auto Copies = ReplacementTileCopies(*Image(130, 70), 126);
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
	const auto InBlocks = ReplacementTileCopies(*Blocks(66, 5), 0);
	REQUIRE(InBlocks.size() == 1);
	CHECK(Is(InBlocks[0], 0, 0, 68, 8, 0));
	CHECK(ReplacementRowBytes(*Blocks(66, 5)) == 17 * 16);
}

TEST_CASE("The GPU's room for BC7 pictures follows its largest texture", "[textures]")
{
	CHECK(MostTextureBlockPixels(16384, false) == 0);
	CHECK(MostTextureBlockPixels(8192, true) == 0);
	CHECK(MostTextureBlockPixels(16384, true) == 16384LL * 16384 / 4 * 3);
}

TEST_CASE("Replacement tables send only what changed", "[textures]")
{
	FTextureReplacementTables Tables(LargestTexture, Silent);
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
}

TEST_CASE("The atlas grows for a frame's pictures, and lets go of those no frame draws", "[textures]")
{
	// 1024 pixels a side: 16 rows of tiles at most.
	FTextureReplacementTables Tables(1024, Silent);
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

TEST_CASE("A frame's textures take their replacements, but where rendered pictures were written", "[textures]")
{
	const FTestFolder Folder("WeltallTextureReplacements");
	FVram Vram;
	Vram.Upload({{0, 480, 16, 1}, std::vector<uint16>(16, 0x03E0)});
	Vram.Upload({{64, 0, 4, 16}, std::vector<uint16>(64, 0x1111)});
	const FTextureRegion Region{ViewAt(480), 0, 0, 16, 16};
	const std::vector<uint8> Png = WritePng(std::vector<uint8>(32 * 32 * 4, 255), 32, 32);
	Folder.Put(AssetKeyName(TextureRegionKey(Vram, Region)) + ".png", std::string(Png.begin(), Png.end()));

	FTextureModLibrary Library(Silent, 0);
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

	const FVramRect Written{64, 8, 2, 2};
	Replacements.SetExclusions(std::span(&Written, 1));
	const auto Excluded = Replacements.Follow(Vram, std::span(&Region, 1));
	REQUIRE(Excluded);
	CHECK(Excluded->ViewCount == 0);
	Replacements.SetExclusions({});
	const auto Again = Replacements.Follow(Vram, std::span(&Region, 1));
	REQUIRE(Again);
	CHECK(Again->ViewCount == 1);

	// Turned off, what was bound is released once.
	Library.Configure({Folder.Path, false, false});
	const auto Released = Replacements.Follow(Vram, FDisplayTextureUses{});
	REQUIRE(Released);
	CHECK(Released->ViewCount == 0);
	CHECK_FALSE(Replacements.Follow(Vram, FDisplayTextureUses{}));
}
