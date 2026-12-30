#pragma once

#include "Foundation/Report.h"
#include "Graphics/Vram.h"
#include "Graphics/SpriteFramePictures.h"
#include "Graphics/TextureRegion.h"
#include "Scene/ScenePictures.h"
#include "Textures/TextureFiles.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Weltall
{
	/**
	 * The pictures of sprites' whole frames that the packs in a textures folder hold (FSpriteFramePictures), and the reading
	 * of one as a frame shows it. The game's thread's, but for the makers it hands out.
	 */
	class FSpriteFramePacks
	{
	public:
		/** Where in a pack its pictures are listed, and the files beside it that list their other colours and the frames by their parts. */
		static constexpr std::string_view IndexPath = "xhd_frames/index.txt";
		static constexpr std::string_view TableName = "tables.txt";
		static constexpr std::string_view PartsName = "parts.txt";

		WELTALLCORE_API explicit FSpriteFramePacks(FReportLine InReport);

		WELTALLCORE_API void Empty();
		/** Takes the pictures an index lists; those of a frame already known are left out. */
		WELTALLCORE_API void Add(const FTextureFile& Index, const std::filesystem::path& Root);
		std::size_t Num() const { return Pictures->Num(); }

		/** A frame's picture, and the key and the view of it in the colours this frame has. */
		struct FFrame
		{
			uint64 Key = 0;
			uint32 View = 0;
			FSpriteFramePicture Picture;
			/** All its pixels blend, its parts being semi-transparent and their texels ones that do. */
			bool bBlends = false;
			/** Where it lies (FSpriteFrameLookup). */
			FSpriteCorners Corners{};
			std::vector<FSpriteCorners> Cuts;
			/** Found by the game's colours, the port showing the sprite in others: what gives the picture those. */
			FPictureRecolouring Recolouring = nullptr;
		};

		/** Another picture of a frame's group, by its key: one that is likely to be drawn soon. */
		struct FMate
		{
			uint64 Key = 0;
			uint32 File = 0;
			FPictureRecolouring Recolouring = nullptr;
		};

		/**
		 * The picture of the frame these parts draw, their texels read from Vram when they or the parts have changed since it
		 * was last asked. None where no pack has one, or HasOwn says so of a part's cell.
		 */
		WELTALLCORE_API std::optional<FFrame> Find(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, const std::function<bool(const FTextureRegion&)>& HasOwn);

		/** What reads the frame's picture on any thread, in the colours its parts show now. What it reads is null when it cannot be read. */
		WELTALLCORE_API std::function<std::shared_ptr<FTextureModImage>()> Maker(const std::filesystem::path& Root, const FVram& Vram, std::span<const FSpriteQuad* const> Parts,
			const FFrame& Frame, int64 MaxPixels) const;
		/** The pictures of the frame's group, and what reads one of them as Maker does. */
		WELTALLCORE_API std::vector<FMate> Mates(const FFrame& Frame) const;
		WELTALLCORE_API std::function<std::shared_ptr<FTextureModImage>()> MateMaker(const std::filesystem::path& Root, const FMate& Mate, int64 MaxPixels) const;

	private:
		/** An index's pictures: the number of its first file, and the index, which the files' names start from. */
		struct FPack
		{
			uint32 FirstFile = 0;
			FTextureFile Index;
		};

		/** What a sprite's parts were found to draw, and the state of VRAM they were read in. */
		struct FNamed
		{
			uint32 Lineage = 0;
			uint32 Revision = 0;
			std::optional<FFrame> Frame;
		};

		/** How a picture is changed as it is read: its shifts and the colours they go by, then the port's recolouring, and whether it is made to blend. */
		struct FChange
		{
			uint32 Shifts = 0;
			FSpriteFrameColors Colors{};
			bool bBlends = false;
			FPictureRecolouring Recolouring = nullptr;
		};
		std::function<std::shared_ptr<FTextureModImage>()> Reader(const std::filesystem::path& Root, uint32 File, FChange Change, int64 MaxPixels) const;

		FReportLine Report;
		std::shared_ptr<FSpriteFramePictures> Pictures;
		std::vector<FPack> Packs;
		std::unordered_map<uint64, FNamed> Named;
		/** The view each picture is drawn through, by its key. */
		std::unordered_map<uint64, uint32> Views;
	};
}
