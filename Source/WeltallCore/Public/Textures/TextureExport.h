#pragma once

#include "Foundation/Report.h"
#include "Foundation/Result.h"
#include "Foundation/Workers.h"
#include "Media/GameFileIndex.h"
#include "Media/Iso9660.h"

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

namespace Weltall
{
	class FDiscTextureCatalogue;
	struct FTextureSheetPicture;

	/**
	 * Every original texture picture of a disc (FDiscTextureCatalogue) saved as a PNG below a textures folder's originals,
	 * named by its key, in the folder of the item it was first found in and linked into the folder of each later item that
	 * draws it, or on a sheet of a streamed sprite's cells with its layout beside it (FTextureSheetLayout), with an index
	 * listing every item each picture appears in. Existing files are kept, so an export cancelled or run again goes on
	 * where it stopped. The disc is a detached copy, read without replacements. One thread at a time.
	 */
	class FTextureExport
	{
	public:
		WELTALLCORE_API static TResult<std::unique_ptr<FTextureExport>> Open(const FIso9660& Disc, const FGameFileIndex& Index, const std::filesystem::path& TexturesFolder,
			FReportLine Report);
		WELTALLCORE_API ~FTextureExport();

		/** Saves the next item's new pictures; true once every item is done and the index is written. An unreadable item is reported and passed. */
		WELTALLCORE_API TResult<bool> Step();
		WELTALLCORE_API std::size_t CompletedItems() const;
		WELTALLCORE_API std::size_t TotalItems() const;

		/** The index's name, below the originals. */
		static constexpr std::string_view IndexName = "index.tsv";

	private:
		FTextureExport(const FIso9660& InDisc, const FGameFileIndex& InIndex, const std::filesystem::path& TexturesFolder, FReportLine InReport);
		bool WriteIndex() const;
		/** A sheet's PNG and its layout beside it, unless its PNG is there already. */
		bool WriteSheet(const std::filesystem::path& Folder, const std::string& Name, std::span<const FTextureSheetPicture> Pictures) const;
		std::filesystem::path FolderOf(std::size_t Item) const;

		FIso9660 Disc;
		FGameFileIndex Index;
		std::unique_ptr<FDiscTextureCatalogue> Catalogue;
		std::filesystem::path Originals;
		std::filesystem::path Root;
		FReportLine Report;
		/** The item whose folder holds each picture's PNG. */
		std::unordered_map<uint64, std::size_t> FirstItems;
		bool bDone = false;
		/** They pack an item's PNGs beside one another. */
		FWorkers Writers;
	};
}
