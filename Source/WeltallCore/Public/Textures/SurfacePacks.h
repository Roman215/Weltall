#pragma once

#include "Foundation/Report.h"
#include "Graphics/SurfacePictures.h"
#include "Textures/TextureFiles.h"
#include "WorldMap/WorldMapGroundPictures.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Weltall
{
	class FBeetleTexturePacks;
	class FVram;

	/**
	 * The pictures of models' whole surfaces, their floors and walls without the seams between their tiles, that the packs in
	 * a textures folder hold (FSurfacePictures), and the state their pages are in now; and those of the world map's
	 * grounds (FWorldMapGroundPictures). The game's thread's.
	 */
	class FSurfacePacks
	{
	public:
		WELTALLCORE_API explicit FSurfacePacks(FReportLine InReport);

		/** Whether a file is the index of a map's or a stage's surfaces: one in a folder of its own below a pack's "xhd_ground". */
		WELTALLCORE_API static bool IsIndex(std::string_view Within);
		/** The name of the ground a file is the index of (WorldMapGroundName): the name of its folder below a pack's "xhd_world". */
		WELTALLCORE_API static std::optional<uint64> GroundOfIndex(std::string_view Within);

		WELTALLCORE_API void Empty();
		/** Takes the pictures an index lists. */
		WELTALLCORE_API void Add(const FTextureFile& Index, const std::filesystem::path& Root);
		const FSurfacePictures& Pictures() const { return Listed; }
		/** Takes a ground's index, read once the ground is drawn; one a pack before it has keeps that one's. */
		void AddGround(uint64 Name, FTextureFile&& Index) { Grounds.try_emplace(Name, FGround{std::move(Index), nullptr, false}); }
		std::size_t GroundCount() const { return Grounds.size(); }
		/** A ground's pictures, their files numbered after all those before; null where no pack has any, or its index is wrong. */
		WELTALLCORE_API const FWorldMapGroundPictures* Ground(uint64 Name, int32 BlocksX, int32 BlocksZ, const std::filesystem::path& Root);
		/** A picture's file by its number (FSurfacePicture::File, or a ground's), none when the pack lacks it. */
		const std::optional<FTextureFile>& File(uint32 Number) const { return Files[Number]; }
		/** The key its picture is kept under; it has to have one. */
		WELTALLCORE_API uint64 KeyOf(uint32 Number);

		/** The state of the page a view reads from Vram as Packs' pictures of its uploads make it (AddPagePicture). */
		WELTALLCORE_API uint32 PageState(const FVram& Vram, uint32 View, const FBeetleTexturePacks& Packs);

	private:
		struct FPage
		{
			uint32 Lineage = 0;
			/** VRAM's own when it was last looked at. */
			uint32 Revision = 0;
			uint32 Units = 0;
			uint32 Clut = 0;
			uint32 State = 0;
		};

		struct FGround
		{
			FTextureFile Index;
			/** Null when its index could not be read. */
			std::shared_ptr<const FWorldMapGroundPictures> Pictures;
			bool bRead = false;
		};

		FReportLine Report;
		FSurfacePictures Listed;
		std::unordered_map<uint64, FGround> Grounds;
		/** The surfaces' files, then those of the grounds drawn so far. */
		std::vector<std::optional<FTextureFile>> Files;
		/** Their keys, once asked for; 0 before. */
		std::vector<uint64> Keys;
		/** The states last worked out, by their views, and the state of VRAM they were read in. */
		std::unordered_map<uint32, FPage> Pages;
	};
}
