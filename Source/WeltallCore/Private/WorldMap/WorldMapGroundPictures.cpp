#include "WorldMap/WorldMapGroundPictures.h"

#include "Foundation/LittleEndian.h"
#include "Graphics/PackIndex.h"
#include "Graphics/Vram.h"
#include "WorldMap/WorldMapDrawing.h"
#include "WorldMap/WorldMapDrawingTables.h"
#include "WorldMap/WorldMapScene.h"

#include <algorithm>
#include <span>

namespace Weltall
{
	namespace
	{
		constexpr int32 PageUnits = 128;
		constexpr int32 PageRows = 256;
		constexpr int32 PaletteColors = 256;
		constexpr std::size_t MaskDigits = 4;

		/** The rectangles of VRAM the scene's animations write: as many of those the program knows as the scene's section counts. */
		void AddAnimatedRects(std::span<const uint8> Section, std::span<const FWorldMapTextureAnimation> Known, std::vector<FVramRect>& Rects)
		{
			const std::size_t Count = Section.size() >= 4 ? std::min<std::size_t>(LittleEndian::ReadU32(Section, 0), Known.size()) : 0;
			for (const FWorldMapTextureAnimation& Animation : Known.first(Count))
			{
				Rects.push_back(Animation.Rect);
			}
		}

		/** The digest of a rectangle of VRAM's units, 0 for those the animations write. */
		uint64 HashUnits(const FVram& Vram, const std::vector<FVramRect>& Animated, int32 X, int32 Y, int32 Width, int32 Height, uint64 Hash)
		{
			for (int32 Row = Y; Row < Y + Height; ++Row)
			{
				for (int32 Column = X; Column < X + Width; ++Column)
				{
					const bool bAnimated = std::any_of(Animated.begin(), Animated.end(), [Column, Row](const FVramRect& Rect)
					{
						return Column >= Rect.X && Column < Rect.X + Rect.Width && Row >= Rect.Y && Row < Rect.Y + Rect.Height;
					});
					Hash = PackHashNumber(bAnimated ? 0 : Vram.At(Column, Row), 2, Hash);
				}
			}
			return Hash;
		}
	}

	uint64 WorldMapGroundName(const FWorldMapScene& Scene, const FWorldMapDrawingTables& Tables, const FVram& Vram)
	{
		constexpr int32 LastRow = FWorldMapTerrain::QuadrantSide - 1;
		const FWorldMapTerrain& Terrain = Scene.Terrain;
		uint64 Hash = PackHashNumber(static_cast<uint32>(Terrain.BlocksX()), 4, PackHashStart);
		Hash = PackHashNumber(static_cast<uint32>(Terrain.BlocksZ()), 4, Hash);
		std::array<bool, WorldMapTerrainPages.size()> Used{};
		for (int32 Block = 0; Block < Terrain.BlockCount(); ++Block)
		{
			for (int32 Quadrant = 0; Quadrant < 4; ++Quadrant)
			{
				for (int32 Row = 0; Row <= LastRow; ++Row)
				{
					for (int32 Column = 0; Column <= LastRow; ++Column)
					{
						const uint32 Word = Terrain.VertexWord(Block, Quadrant, Column, Row);
						Hash = PackHashNumber(Word, 4, Hash);
						if (Row < LastRow && Column < LastRow)
						{
							Used[WorldMapTerrainPageOf(Word)] = true;
						}
					}
				}
			}
		}
		std::vector<FVramRect> Animated;
		AddAnimatedRects(Scene.AnimatedTexturesA, Tables.PaletteAnimations, Animated);
		AddAnimatedRects(Scene.AnimatedTexturesB, Tables.TileAnimations, Animated);
		for (std::size_t Number = 0; Number < Used.size(); ++Number)
		{
			if (Used[Number])
			{
				const FTexturePage Page = FTexturePage::FromAttribute(WorldMapTerrainPages[Number]);
				Hash = PackHashNumber(Number, 1, Hash);
				Hash = HashUnits(Vram, Animated, Page.X, Page.Y, PageUnits, PageRows, Hash);
			}
		}
		for (const int32 Row : {WorldMapFogRow, WorldMapFogRow + WorldMapFogLevels})
		{
			Hash = HashUnits(Vram, Animated, 0, Row, PaletteColors, 1, Hash);
		}
		return Hash;
	}

	TResult<FWorldMapGroundPictures> FWorldMapGroundPictures::Read(std::string_view Index, int32 BlocksX, int32 BlocksZ, uint32 FirstFile)
	{
		FWorldMapGroundPictures Read;
		Read.Blocks.resize(static_cast<std::size_t>(BlocksX * BlocksZ));
		std::vector<bool> Listed(Read.Blocks.size());
		const std::size_t Wrong = EachPackLine(Index, [&](std::string_view Line)
		{
			int32 Row = 0;
			int32 Column = 0;
			if (!ReadPackNumber(Line, Row) || !ReadPackNumber(Line, Column) || Row < 0 || Row >= BlocksZ || Column < 0 || Column >= BlocksX)
			{
				return false;
			}
			const std::string_view File = NextPackWord(Line);
			const std::string_view Moving = NextPackWord(Line);
			const std::size_t Number = static_cast<std::size_t>(Row * BlocksX + Column);
			FBlock& Block = Read.Blocks[Number];
			if (Listed[Number] || Moving.size() != Block.Moving.size() * MaskDigits)
			{
				return false;
			}
			Listed[Number] = true;
			for (std::size_t Cells = 0; Cells < Block.Moving.size(); ++Cells)
			{
				if (!ParsePackNumber(Moving.substr(Cells * MaskDigits, MaskDigits), Block.Moving[Cells], 16))
				{
					return false;
				}
			}
			if (File != "-")
			{
				Block.File = FirstFile + static_cast<uint32>(Read.Named.size());
				Read.Named.emplace_back(File);
			}
			return true;
		});
		if (Wrong != 0)
		{
			return MakeError("line " + std::to_string(Wrong) + " is not a block of the ground's");
		}
		if (const auto Missing = std::find(Listed.begin(), Listed.end(), false); Missing != Listed.end())
		{
			return MakeError("block " + std::to_string(Missing - Listed.begin()) + " of the ground is not listed");
		}
		return Read;
	}
}
