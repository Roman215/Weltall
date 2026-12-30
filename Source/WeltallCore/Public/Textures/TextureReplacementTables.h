#pragma once

#include "Foundation/Report.h"
#include "Foundation/Types.h"
#include "Scene/ScenePictures.h"
#include "Textures/SurfaceAtlas.h"
#include "Textures/TextureReplacementBindings.h"

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Weltall
{
	/** The textures the shaders find replacements in (TextureReplacements.ush). */
	namespace ReplacementTextures
	{
		/** An atlas's tiles, each picture's one after another. */
		inline constexpr int32 TileSize = 64;
		/** The tiles across the atlas of what stands for texels, 512 MiB at its largest; the surfaces' has its own (FSurfaceAtlas). */
		inline constexpr int32 AtlasColumns = 128;
		inline constexpr int32 MaxAtlasRows = 256;
		/** A view's map of its texels to regions, and how many lie beside each other. */
		inline constexpr int32 MapTexels = 256;
		inline constexpr int32 MapsAcross = 16;
		/** The texels a row of the regions' texture, of the palettes' (one a region) and at most of the views'. */
		inline constexpr int32 RegionsWidth = 1024;
		inline constexpr int32 PaletteWidth = 256;
		inline constexpr int32 LookupWidth = 1024;
		inline constexpr uint32 EmptyView = 0xFFFFFFFF;
	}

	/** One copy of a picture's tiles into its atlas: Width x Height pixels from Offset bytes into the picture's data. */
	struct FReplacementTileCopy
	{
		int32 X = 0;
		int32 Y = 0;
		int32 Width = 0;
		int32 Height = 0;
		std::size_t Offset = 0;
	};

	/** The bytes a row of the picture's data takes, a row of blocks for one of BC7. */
	WELTALLCORE_API int32 ReplacementRowBytes(const FTextureModImage& Image);
	/** The copies that lay the picture in an atlas of Columns tiles a row from FirstTile on, a row of its tiles at a time as far as the atlas's rows let one copy take them. */
	WELTALLCORE_API std::vector<FReplacementTileCopy> ReplacementTileCopies(const FTextureModImage& Image, uint32 FirstTile, int32 Columns);
	/**
	 * Writes the picture's data into Into, which has its size, as its Copies want it: each one's rows end to end, one copy
	 * after the other, their offsets from then on into that. For the drivers that read a copy's rows no other way.
	 */
	WELTALLCORE_API void PackReplacementTiles(const FTextureModImage& Image, std::span<FReplacementTileCopy> Copies, std::span<std::byte> Into);

	/** What has changed in the textures the shaders find replacements in, for the GPU: all else in them stays. */
	struct FTextureReplacementUploads
	{
		struct FAtlas
		{
			/** Its tiles across, and whether they are BC7 blocks. */
			int32 Columns = 0;
			bool bBlocks = false;
			/** Its rows of tiles, and those it had before, which move into a new one. */
			int32 Rows = 0;
			int32 OldRows = 0;
			bool bNew = false;
			/** The pictures that come into it, and the first tile of each. */
			std::vector<std::pair<std::shared_ptr<const FTextureModImage>, uint32>> Pictures;
		};

		/** That of the pictures that stand for texels, and that of surfaces'. */
		std::array<FAtlas, 2> Atlases;
		/** The rows of maps, in a new texture with bNewMaps, and the maps that change, by their places. */
		int32 MapRows = 0;
		bool bNewMaps = false;
		std::vector<std::pair<int32, std::vector<uint16>>> Maps;
		/** The regions' entries and their colours, whole; empty when none changed. */
		std::vector<std::array<uint32, 4>> Regions;
		std::vector<uint16> Palettes;
		/** With bViews, the lookup from a view to its map, a power of two of entries. */
		bool bViews = false;
		std::vector<std::array<uint32, 4>> Views;
		uint32 ViewCount = 0;
	};

	/**
	 * Where the bound replacements lie in the textures the shaders find them in: their pictures' 64-pixel tiles in an atlas
	 * that keeps a picture while frames draw it and for a while after, or for a whole surface's (FTextureModImage::bSurface)
	 * in the other one; for each view a map of its texels to the regions drawn there, the regions (their pictures, and where
	 * the whole picture lies when a region is part of a larger one) with the colours each was matched with, and a hash lookup
	 * from a view to its map. The game's thread's.
	 */
	class FTextureReplacementTables
	{
	public:
		/** For a GPU whose textures are MostTextureSize a side at most, and that keeps surfaces' pictures in Surfaces. */
		WELTALLCORE_API FTextureReplacementTables(int32 MostTextureSize, const FSurfaceAtlas& Surfaces, FReportLine InReport);

		/** Lays out the bound regions: what the GPU is to be sent for the frames that draw with them. */
		WELTALLCORE_API FTextureReplacementUploads Update(std::span<const FBoundTextureRegion> Bound);
		/** Whether a picture lies in its atlas: one that found no room leaves its regions their original textures. */
		bool Holds(const FTextureModImage& Image) const { return Resident.contains(&Image); }

	private:
		struct FResidentPicture
		{
			std::shared_ptr<const FTextureModImage> Image;
			uint32 FirstTile = 0;
			uint32 Tiles = 0;
			uint64 LastFrame = 0;
		};

		struct FAtlas
		{
			int32 Columns = 0;
			int32 MostRows = 0;
			bool bBlocks = false;
			int32 Rows = 0;
			/** Runs of free tiles as first and count, in order. */
			std::vector<std::pair<uint32, uint32>> FreeRuns;

			bool Allocate(uint32 Count, uint32& First);
			void Free(uint32 First, uint32 Count);
		};

		struct FRegionKey
		{
			FTextureRegion Region;
			const FTextureModImage* Image = nullptr;
			const std::vector<uint16>* Palette = nullptr;

			bool operator==(const FRegionKey&) const = default;
		};

		struct FHashRegionKey
		{
			std::size_t operator()(const FRegionKey& Key) const;
		};

		struct FSlot
		{
			int32 Number = 0;
			/** The regions drawn on the view, in precedence, as the map was last made from them. */
			std::vector<uint32> Regions;
			std::vector<uint16> Map;
		};

		void MakeResident(const std::shared_ptr<const FTextureModImage>& Image, FTextureReplacementUploads& Uploads);
		/** Lays an atlas's pictures, all of them this frame's, one after another where they leave Count tiles free; false when they do not, or lie so already. */
		bool Repack(std::size_t Which, uint32 Count, FTextureReplacementUploads& Uploads);
		uint32 RegionId(const FBoundTextureRegion& Bound, const FResidentPicture& Picture, bool& bChanged);
		/** True when a region has come to have all of its rectangle to itself, or has no longer. */
		bool MakeMap(FSlot& Slot);
		/** Open addressing from each view's hash; a view that would need more probes than the shaders make grows the table. */
		std::vector<std::array<uint32, 4>> MakeLookup() const;

		FReportLine Report;
		std::unordered_map<const FTextureModImage*, FResidentPicture> Resident;
		std::array<FAtlas, 2> Atlases;
		std::unordered_map<FRegionKey, uint32, FHashRegionKey> RegionIds;
		std::vector<uint32> FreeRegionIds;
		std::vector<std::array<uint32, 4>> RegionEntries;
		std::vector<uint16> PaletteRows;
		std::vector<uint64> RegionLastFrame;
		std::unordered_map<uint32, FSlot> Slots;
		std::vector<int32> FreeSlots;
		int32 SlotCount = 0;
		int32 MapRows = 0;
		uint64 Frame = 0;
		bool bWarnedBudget = false;
	};
}
