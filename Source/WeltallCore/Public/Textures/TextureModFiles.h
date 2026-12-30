#pragma once

#include "Foundation/Report.h"
#include "Graphics/TextureSheet.h"
#include "Scene/ScenePictures.h"
#include "Textures/BeetleTexturePacks.h"
#include "Textures/SpriteFramePacks.h"
#include "Textures/SurfacePacks.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Weltall
{
	/**
	 * Where a textures folder's replacements are, by key: PNGs whose names end in their key, and the pictures of sheets (a
	 * PNG with its layout beside it, FTextureSheetLayout); and the pictures of Beetle PSX HW texture packs, by their names
	 * (FBeetleTexturePacks). A zip archive in the folder is read as a folder of its name. The game's thread's, but for the
	 * readers it hands out.
	 */
	class FTextureModFiles
	{
	public:
		WELTALLCORE_API explicit FTextureModFiles(FReportLine InReport);

		/** How the packs a link stands for are opened; without it none are. */
		void SetLinkedPacks(FOpenLinkedPack Open) { OpenLinked = std::move(Open); }
		/**
		 * Finds every replacement below Folder but the originals and the packs Off names (TexturePackOf). A key named twice
		 * takes the first file by path, a PNG of its own before a sheet's picture.
		 */
		WELTALLCORE_API void Find(const std::filesystem::path& Folder, const std::filesystem::path& Root, std::span<const std::string> Off = {});
		WELTALLCORE_API void Empty();
		bool Contains(uint64 Key) const { return Pngs.contains(Key) || Cells.contains(Key); }
		std::size_t Count() const { return Pngs.size() + Cells.size(); }
		const FBeetleTexturePacks& Packs() const { return Beetle; }
		/** The pictures packs hold of sprites' whole frames. */
		FSpriteFramePacks& Frames() { return SpriteFrames; }
		const FSpriteFramePacks& Frames() const { return SpriteFrames; }
		/** The pictures packs hold of models' whole surfaces. */
		FSurfacePacks& Surfaces() { return SurfacePictures; }
		const FSurfacePacks& Surfaces() const { return SurfacePictures; }
		void ShowPackKinds(uint8 Kinds) { Beetle.Show(Kinds); }

		/** A picture read: its pixels, or its size alone when they would exceed the budget, or a failure. */
		struct FRead
		{
			std::shared_ptr<FTextureModImage> Image;
			int32 Width = 0;
			int32 Height = 0;
			bool bFailed = false;
		};

		/** Key's picture read, and every other picture of its sheet when it lies on one. */
		struct FDecoded
		{
			uint64 Key = 0;
			FRead Read;
			std::vector<std::pair<uint64, std::shared_ptr<FTextureModImage>>> Others;
		};

		/**
		 * Reads Key's picture for a region Width x Height texels when called, on any thread: a picture of any size up to
		 * MaxScale times the region's each way, its pixels decoded when there are no more than MaxPixels. Empty when Key has
		 * no file.
		 */
		WELTALLCORE_API std::function<FDecoded()> Reader(uint64 Key, int32 Width, int32 Height, int64 MaxPixels) const;
		/** The sheet Key lies on, none otherwise: its pictures all come from one reading. */
		WELTALLCORE_API std::optional<std::size_t> SheetOf(uint64 Key) const;

		static constexpr int32 MaxScale = 16;

	private:
		struct FSheet
		{
			FTextureFile Png;
			FTextureSheetLayout Layout;
		};

		/** The sheets of these layouts, found with the PNGs beside them; how many of their keys another picture has already. */
		int32 AddSheets(std::span<const FFoundTextureFile> Layouts);

		FReportLine Report;
		FOpenLinkedPack OpenLinked;
		std::filesystem::path Root;
		std::unordered_map<uint64, FTextureFile> Pngs;
		std::vector<std::shared_ptr<const FSheet>> Sheets;
		/** The sheet of each key a sheet holds. */
		std::unordered_map<uint64, std::size_t> Cells;
		FBeetleTexturePacks Beetle;
		FSpriteFramePacks SpriteFrames;
		FSurfacePacks SurfacePictures;
	};
}
