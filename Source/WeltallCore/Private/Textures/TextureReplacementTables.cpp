#include "Textures/TextureReplacementTables.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <map>
#include <string>

namespace Weltall
{
	using namespace ReplacementTextures;

	namespace
	{
		constexpr uint32 MostProbes = 8;
		constexpr std::size_t MostLookupSlots = 65536;
		constexpr uint32 NoPalette = 0xFFFFFFFF;
		constexpr int32 FirstAtlasRows = 8;
		/** How many frames a picture stays in the atlas undrawn while that has not grown past KeptAtlasRows: an animation's pictures come back. */
		constexpr uint64 KeptFrames = 1200;
		constexpr int32 KeptAtlasRows = 64;
		/** A region's entries: its picture's first tile, size, rectangle in the view and colours; then the whole picture's place in the view, size in texels and flags. */
		constexpr std::size_t EntriesPerRegion = 2;
		/** The flags: its alpha is its pixels' kinds; no other region has a texel of its rectangle; its colours follow the CLUT's. */
		constexpr uint32 KindsFromAlpha = 1;
		constexpr uint32 AllItsOwn = 2;
		constexpr uint32 FollowsColors = 4;
		constexpr int32 PixelsInBlock = 4;
		constexpr int32 BytesInBlock = 16;

		int32 RoundedUpBy(int32 Value, int32 Divisor)
		{
			return (Value + Divisor - 1) / Divisor;
		}

		std::size_t AtlasOf(const FTextureModImage& Image)
		{
			return Image.bSurface ? 1 : 0;
		}

		/** The same mixing as the shaders' ReplacementHash. */
		uint32 HashView(uint32 Key)
		{
			Key ^= Key >> 16;
			Key *= 0x7FEB352D;
			Key ^= Key >> 15;
			Key *= 0x846CA68B;
			return Key ^ (Key >> 16);
		}
	}

	int32 ReplacementRowBytes(const FTextureModImage& Image)
	{
		return Image.Blocks.empty() ? Image.Width * 4 : RoundedUpBy(Image.Width, PixelsInBlock) * BytesInBlock;
	}

	std::vector<FReplacementTileCopy> ReplacementTileCopies(const FTextureModImage& Image, uint32 FirstTile, int32 Columns)
	{
		const bool bBlocks = !Image.Blocks.empty();
		// Blocks go in whole, those of an edge with what lies past it.
		const auto Whole = [bBlocks](int32 Pixels) { return bBlocks ? RoundedUpBy(Pixels, PixelsInBlock) * PixelsInBlock : Pixels; };
		const int32 ImageWidth = Whole(Image.Width);
		const int32 ImageHeight = Whole(Image.Height);
		const std::size_t Pitch = static_cast<std::size_t>(ReplacementRowBytes(Image));
		const int32 Across = RoundedUpBy(Image.Width, TileSize);
		const int32 Down = RoundedUpBy(Image.Height, TileSize);
		std::vector<FReplacementTileCopy> Copies;
		for (int32 Y = 0; Y < Down; ++Y)
		{
			const std::size_t Row = static_cast<std::size_t>(Y * TileSize / (bBlocks ? PixelsInBlock : 1)) * Pitch;
			for (int32 X = 0; X < Across;)
			{
				const int32 Tile = static_cast<int32>(FirstTile) + Y * Across + X;
				const int32 Run = std::min(Across - X, Columns - Tile % Columns);
				Copies.push_back({Tile % Columns * TileSize, Tile / Columns * TileSize, std::min(Run * TileSize, ImageWidth - X * TileSize), std::min(TileSize, ImageHeight - Y * TileSize),
					Row + static_cast<std::size_t>(bBlocks ? X * TileSize / PixelsInBlock * BytesInBlock : X * TileSize * 4)});
				X += Run;
			}
		}
		return Copies;
	}

	void PackReplacementTiles(const FTextureModImage& Image, std::span<FReplacementTileCopy> Copies, std::span<std::byte> Into)
	{
		const bool bBlocks = !Image.Blocks.empty();
		const std::vector<uint8>& Data = bBlocks ? Image.Blocks : Image.Rgba;
		const std::size_t Pitch = static_cast<std::size_t>(ReplacementRowBytes(Image));
		std::size_t Written = 0;
		for (FReplacementTileCopy& Copy : Copies)
		{
			const std::size_t RowBytes = static_cast<std::size_t>(bBlocks ? Copy.Width / PixelsInBlock * BytesInBlock : Copy.Width * 4);
			const std::size_t Rows = static_cast<std::size_t>(bBlocks ? Copy.Height / PixelsInBlock : Copy.Height);
			const std::size_t From = std::exchange(Copy.Offset, Written);
			for (std::size_t Row = 0; Row < Rows; ++Row)
			{
				std::memcpy(Into.data() + Written, Data.data() + From + Row * Pitch, RowBytes);
				Written += RowBytes;
			}
		}
	}

	FTextureReplacementTables::FTextureReplacementTables(int32 MostTextureSize, const FSurfaceAtlas& Surfaces, FReportLine InReport) : Report(std::move(InReport))
	{
		Atlases[0].Columns = AtlasColumns;
		Atlases[0].MostRows = std::min(MaxAtlasRows, MostTextureSize / TileSize);
		Atlases[1].Columns = Surfaces.Columns;
		Atlases[1].MostRows = Surfaces.MostRows;
		Atlases[1].bBlocks = Surfaces.bBlocks;
	}

	std::size_t FTextureReplacementTables::FHashRegionKey::operator()(const FRegionKey& Key) const
	{
		uint64 Hash = static_cast<uint64>(Key.Region.View) << 32 | static_cast<uint64>(Key.Region.U) << 24 | static_cast<uint64>(Key.Region.V) << 16 |
			static_cast<uint64>(Key.Region.Width ^ Key.Region.Height << 7);
		Hash = (Hash ^ (Hash >> 29)) * 0xBF58476D1CE4E5B9ULL;
		Hash ^= std::hash<const void*>()(Key.Image) + 31 * static_cast<uint64>(std::hash<const void*>()(Key.Palette));
		Hash = (Hash ^ (Hash >> 32)) * 0x94D049BB133111EBULL;
		return static_cast<std::size_t>(Hash ^ (Hash >> 31));
	}

	bool FTextureReplacementTables::FAtlas::Allocate(uint32 Count, uint32& First)
	{
		const auto Run = std::ranges::find_if(FreeRuns, [Count](const auto& Free) { return Free.second >= Count; });
		if (Run == FreeRuns.end())
		{
			return false;
		}
		First = Run->first;
		Run->first += Count;
		Run->second -= Count;
		if (Run->second == 0)
		{
			FreeRuns.erase(Run);
		}
		return true;
	}

	void FTextureReplacementTables::FAtlas::Free(uint32 First, uint32 Count)
	{
		auto At = std::ranges::find_if(FreeRuns, [First](const auto& Run) { return Run.first >= First; });
		At = FreeRuns.insert(At, {First, Count});
		if (const auto Next = At + 1; Next != FreeRuns.end() && At->first + At->second == Next->first)
		{
			At->second += Next->second;
			FreeRuns.erase(Next);
		}
		if (At != FreeRuns.begin())
		{
			const auto Before = At - 1;
			if (Before->first + Before->second == At->first)
			{
				Before->second += At->second;
				FreeRuns.erase(At);
			}
		}
	}

	bool FTextureReplacementTables::Repack(std::size_t Which, uint32 Count, FTextureReplacementUploads& Uploads)
	{
		FAtlas& Atlas = Atlases[Which];
		const uint32 Tiles = static_cast<uint32>(Atlas.Rows * Atlas.Columns);
		uint32 Used = 0;
		for (const auto& [Key, Picture] : Resident)
		{
			Used += AtlasOf(*Key) == Which ? Picture.Tiles : 0;
		}
		if (Atlas.FreeRuns.size() < 2 || Used + Count > Tiles)
		{
			return false;
		}
		Uploads.Atlases[Which].Pictures.clear();
		uint32 First = 0;
		for (auto& [Key, Picture] : Resident)
		{
			if (AtlasOf(*Key) == Which)
			{
				Picture.FirstTile = First;
				First += Picture.Tiles;
				Uploads.Atlases[Which].Pictures.emplace_back(Picture.Image, Picture.FirstTile);
			}
		}
		Atlas.FreeRuns.assign(1, {First, Tiles - First});
		return true;
	}

	void FTextureReplacementTables::MakeResident(const std::shared_ptr<const FTextureModImage>& Image, FTextureReplacementUploads& Uploads)
	{
		if (Resident.contains(Image.get()))
		{
			return;
		}
		const std::size_t Which = AtlasOf(*Image);
		FAtlas& Atlas = Atlases[Which];
		const uint32 Count = static_cast<uint32>(RoundedUpBy(Image->Width, TileSize) * RoundedUpBy(Image->Height, TileSize));
		uint32 First = 0;
		while (!Atlas.Allocate(Count, First))
		{
			auto Oldest = Resident.end();
			uint64 OldestFrame = Frame;
			for (auto Picture = Resident.begin(); Picture != Resident.end(); ++Picture)
			{
				if (Picture->second.LastFrame < OldestFrame && AtlasOf(*Picture->first) == Which)
				{
					Oldest = Picture;
					OldestFrame = Picture->second.LastFrame;
				}
			}
			const bool bGrowsFirst = Atlas.Rows < std::min(KeptAtlasRows, Atlas.MostRows) && OldestFrame + KeptFrames >= Frame;
			if (Oldest != Resident.end() && !bGrowsFirst)
			{
				Atlas.Free(Oldest->second.FirstTile, Oldest->second.Tiles);
				Resident.erase(Oldest);
				continue;
			}
			if (Atlas.Rows < Atlas.MostRows)
			{
				const int32 Rows = Atlas.Rows == 0 ? std::min(FirstAtlasRows, Atlas.MostRows) : std::min(Atlas.Rows * 2, Atlas.MostRows);
				Atlas.Free(static_cast<uint32>(Atlas.Rows * Atlas.Columns), static_cast<uint32>((Rows - Atlas.Rows) * Atlas.Columns));
				Atlas.Rows = Rows;
				Uploads.Atlases[Which].bNew = true;
				continue;
			}
			if (Repack(Which, Count, Uploads))
			{
				continue;
			}
			if (!bWarnedBudget)
			{
				const int64 MiB = static_cast<int64>(Atlas.Rows) * Atlas.Columns * TileSize * TileSize * (Atlas.bBlocks ? 1 : 4) / (1024 * 1024);
				Report(EReport::Warning, "Texture replacements exceed " + std::to_string(MiB) + " MiB for this scene; the rest keep their original textures");
			}
			bWarnedBudget = true;
			return;
		}
		Uploads.Atlases[Which].Pictures.emplace_back(Image, First);
		Resident.emplace(Image.get(), FResidentPicture{Image, First, Count, Frame});
	}

	uint32 FTextureReplacementTables::RegionId(const FBoundTextureRegion& Bound, const FResidentPicture& Picture, bool& bChanged)
	{
		const FRegionKey Key{Bound.Region, Bound.Image.get(), Bound.Palette.get()};
		if (const auto Found = RegionIds.find(Key); Found != RegionIds.end())
		{
			uint32& FirstTile = RegionEntries[Found->second * EntriesPerRegion][0];
			uint32& Flags = RegionEntries[Found->second * EntriesPerRegion + 1][2];
			const uint32 Followed = (Flags & ~FollowsColors) | (Bound.bFollowsColors ? FollowsColors : 0);
			bChanged = bChanged || FirstTile != Picture.FirstTile || Flags != Followed;
			FirstTile = Picture.FirstTile;
			Flags = Followed;
			return Found->second;
		}
		uint32 Id = static_cast<uint32>(RegionLastFrame.size());
		if (!FreeRegionIds.empty())
		{
			Id = FreeRegionIds.back();
			FreeRegionIds.pop_back();
		}
		else
		{
			RegionEntries.resize(RegionEntries.size() + EntriesPerRegion);
			PaletteRows.resize(PaletteRows.size() + PaletteWidth);
			RegionLastFrame.push_back(0);
		}
		const FTextureRegion& Region = Bound.Region;
		const uint32 Size = static_cast<uint32>(Bound.Image->Width) | static_cast<uint32>(Bound.Image->Height) << 16;
		const uint32 Rect = static_cast<uint32>(Region.U) | static_cast<uint32>(Region.V) << 8 | static_cast<uint32>(Region.Width - 1) << 16 | static_cast<uint32>(Region.Height - 1) << 24;
		const uint32 PictureFirst = static_cast<uint16>(Region.PictureFirstU()) | static_cast<uint32>(static_cast<uint16>(Region.PictureFirstV())) << 16;
		const uint32 PictureTexels = static_cast<uint32>(Region.PictureTexelsWide()) | static_cast<uint32>(Region.PictureTexelsHigh()) << 16;
		RegionEntries[Id * EntriesPerRegion] = {Picture.FirstTile, Size, Rect, Bound.Palette ? Id : NoPalette};
		const uint32 Flags = (Bound.Image->bKindsFromAlpha ? KindsFromAlpha : 0) | (Bound.bFollowsColors ? FollowsColors : 0);
		RegionEntries[Id * EntriesPerRegion + 1] = {PictureFirst, PictureTexels, Flags, 0};
		if (Bound.Palette)
		{
			std::ranges::copy(*Bound.Palette, PaletteRows.begin() + static_cast<std::ptrdiff_t>(Id) * PaletteWidth);
		}
		RegionIds.emplace(Key, Id);
		bChanged = true;
		return Id;
	}

	bool FTextureReplacementTables::MakeMap(FSlot& Slot)
	{
		bool bChanged = false;
		Slot.Map.assign(static_cast<std::size_t>(MapTexels * MapTexels), 0);
		for (const uint32 Id : Slot.Regions)
		{
			const uint32 Rect = RegionEntries[Id * EntriesPerRegion][2];
			const uint32 FirstU = Rect & 0xFF;
			const uint32 FirstV = Rect >> 8 & 0xFF;
			const uint32 Width = (Rect >> 16 & 0xFF) + 1;
			const uint32 Height = (Rect >> 24) + 1;
			uint32 Taken = 0;
			for (uint32 V = FirstV; V < std::min<uint32>(FirstV + Height, MapTexels); ++V)
			{
				uint16* const Row = &Slot.Map[static_cast<std::size_t>(V) * MapTexels];
				for (uint32 U = FirstU; U < std::min<uint32>(FirstU + Width, MapTexels); ++U)
				{
					if (Row[U] == 0)
					{
						Row[U] = static_cast<uint16>(Id + 1);
						++Taken;
					}
				}
			}
			uint32& Flags = RegionEntries[Id * EntriesPerRegion + 1][2];
			const uint32 Told = (Flags & ~AllItsOwn) | (Taken == Width * Height ? AllItsOwn : 0);
			bChanged |= Flags != Told;
			Flags = Told;
		}
		return bChanged;
	}

	std::vector<std::array<uint32, 4>> FTextureReplacementTables::MakeLookup() const
	{
		std::size_t Capacity = 8;
		while (Capacity < Slots.size() * 2)
		{
			Capacity *= 2;
		}
		for (;; Capacity *= 2)
		{
			std::vector<std::array<uint32, 4>> Lookup(Capacity, {EmptyView, 0, 0, 0});
			bool bFits = true;
			for (const auto& [View, Slot] : Slots)
			{
				std::size_t At = HashView(View) & (Capacity - 1);
				uint32 Probe = 0;
				for (; Probe < MostProbes && Lookup[At][0] != EmptyView; ++Probe)
				{
					At = (At + 1) & (Capacity - 1);
				}
				if (Probe == MostProbes)
				{
					bFits = false;
					continue;
				}
				Lookup[At] = {View, static_cast<uint32>(Slot.Number), 0, 0};
			}
			if (bFits || Capacity >= MostLookupSlots)
			{
				if (!bFits)
				{
					Report(EReport::Warning, "Some texture views exceed the replacement lookup's collision limit and keep their original textures");
				}
				return Lookup;
			}
		}
	}

	FTextureReplacementUploads FTextureReplacementTables::Update(std::span<const FBoundTextureRegion> Bound)
	{
		++Frame;
		FTextureReplacementUploads Uploads;
		for (std::size_t Which = 0; Which < Atlases.size(); ++Which)
		{
			Uploads.Atlases[Which].Columns = Atlases[Which].Columns;
			Uploads.Atlases[Which].bBlocks = Atlases[Which].bBlocks;
			Uploads.Atlases[Which].OldRows = Atlases[Which].Rows;
		}
		// Every picture this frame draws stays: room for a new one is made from the others.
		for (const FBoundTextureRegion& Entry : Bound)
		{
			if (const auto Picture = Resident.find(Entry.Image.get()); Picture != Resident.end())
			{
				Picture->second.LastFrame = Frame;
			}
		}
		for (const FBoundTextureRegion& Entry : Bound)
		{
			MakeResident(Entry.Image, Uploads);
		}
		bool bRegionsChanged = false;
		std::unordered_set<uint32> NewIds;
		std::map<uint32, std::vector<uint32>> ViewRegions;
		for (const FBoundTextureRegion& Entry : Bound)
		{
			const auto Picture = Resident.find(Entry.Image.get());
			if (Picture == Resident.end())
			{
				continue;
			}
			bool bNew = false;
			const uint32 Id = RegionId(Entry, Picture->second, bNew);
			if (bNew)
			{
				NewIds.insert(Id);
			}
			bRegionsChanged |= bNew;
			RegionLastFrame[Id] = Frame;
			std::vector<uint32>& Ids = ViewRegions[Entry.Region.View];
			if (std::ranges::find(Ids, Id) == Ids.end())
			{
				Ids.push_back(Id);
			}
		}
		std::erase_if(RegionIds, [&](const auto& Region)
		{
			if (RegionLastFrame[Region.second] == Frame)
			{
				return false;
			}
			FreeRegionIds.push_back(Region.second);
			bRegionsChanged = true;
			return true;
		});
		bool bViewsChanged = false;
		std::erase_if(Slots, [&](const auto& Slot)
		{
			if (ViewRegions.contains(Slot.first))
			{
				return false;
			}
			FreeSlots.push_back(Slot.second.Number);
			bViewsChanged = true;
			return true;
		});
		for (auto& [View, Ids] : ViewRegions)
		{
			const auto [Known, bNewSlot] = Slots.try_emplace(View);
			FSlot& Slot = Known->second;
			if (bNewSlot)
			{
				Slot.Number = SlotCount;
				if (!FreeSlots.empty())
				{
					Slot.Number = FreeSlots.back();
					FreeSlots.pop_back();
				}
				else
				{
					++SlotCount;
				}
				bViewsChanged = true;
			}
			else if (Slot.Regions == Ids && std::ranges::none_of(Ids, [&NewIds](uint32 Id) { return NewIds.contains(Id); }))
			{
				continue;
			}
			Slot.Regions = std::move(Ids);
			bRegionsChanged |= MakeMap(Slot);
			Uploads.Maps.emplace_back(Slot.Number, Slot.Map);
		}
		if (const int32 Needed = RoundedUpBy(SlotCount, MapsAcross); Needed > MapRows)
		{
			MapRows = std::max(Needed, MapRows * 2);
			Uploads.bNewMaps = true;
			Uploads.Maps.clear();
			for (const auto& [View, Slot] : Slots)
			{
				Uploads.Maps.emplace_back(Slot.Number, Slot.Map);
			}
		}
		for (std::size_t Which = 0; Which < Atlases.size(); ++Which)
		{
			Uploads.Atlases[Which].Rows = Atlases[Which].Rows;
		}
		Uploads.MapRows = MapRows;
		if (bRegionsChanged)
		{
			Uploads.Regions = RegionEntries;
			Uploads.Palettes = PaletteRows;
		}
		if (bViewsChanged)
		{
			Uploads.Views = MakeLookup();
			Uploads.ViewCount = static_cast<uint32>(Slots.size());
			Uploads.bViews = true;
		}
		return Uploads;
	}
}
