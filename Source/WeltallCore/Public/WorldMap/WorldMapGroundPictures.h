#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	class FVram;
	struct FWorldMapDrawingTables;
	struct FWorldMapScene;

	/**
	 * The name the HD packs give the ground of a world map scene: a digest of the terrain's size and vertex words, of the
	 * texture pages its cells use and of their two palettes without fog, as Vram holds them, without what the scene's
	 * animations write.
	 */
	WELTALLCORE_API uint64 WorldMapGroundName(const FWorldMapScene& Scene, const FWorldMapDrawingTables& Tables, const FVram& Vram);

	/** The pictures a pack holds of a world map's ground, one a block, its cells drawn whole without the seams between their tiles. */
	class FWorldMapGroundPictures
	{
	public:
		/** A block's cells each way. */
		static constexpr int32 CellsAcross = 16;
		static constexpr uint32 NoFile = 0xFFFFFFFF;

		/**
		 * Reads a ground's index, a line a block, all of them: "<row> <column> <file> <moving cells>", '-' for a block
		 * without a picture; the moving cells are 64 hexadecimal digits, four a row of cells from the north, their lowest bit the
		 * cell farthest west. '#' begins a comment. The files are numbered from FirstFile in the order they are listed.
		 */
		WELTALLCORE_API static TResult<FWorldMapGroundPictures> Read(std::string_view Index, int32 BlocksX, int32 BlocksZ, uint32 FirstFile = 0);

		/** The files as the index names them. */
		const std::vector<std::string>& Files() const { return Named; }

		/**
		 * The number of the file whose picture holds a cell of a block (column from the west, row from the north), NoFile
		 * where it is drawn from its tile: one whose texels or colours move, or of a block without a picture.
		 */
		uint32 FileOf(int32 Block, int32 Column, int32 Row) const
		{
			const FBlock& Asked = Blocks[static_cast<std::size_t>(Block)];
			return (Asked.Moving[static_cast<std::size_t>(Row)] >> Column & 1) != 0 ? NoFile : Asked.File;
		}

	private:
		struct FBlock
		{
			uint32 File = NoFile;
			std::array<uint16, CellsAcross> Moving{};
		};

		std::vector<FBlock> Blocks;
		std::vector<std::string> Named;
	};
}
