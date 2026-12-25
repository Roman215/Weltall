#pragma once

#include "Foundation/Report.h"
#include "Foundation/Types.h"
#include "Foundation/ZipArchive.h"
#include "Textures/LinkedTexturePack.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/** The folder below a textures folder that holds original pictures, which are never read as replacements. */
	inline constexpr std::string_view TextureOriginalsFolder = "original";

	/** A zip archive in a textures folder, or one a link there stands for (FLinkedTexturePack), its files read in place. */
	struct FTextureArchive
	{
		std::filesystem::path Path;
		std::shared_ptr<const FZipArchive> Zip;
	};

	/** A file of a textures folder: one on disk, or one inside a zip archive there. */
	struct FTextureFile
	{
		/** On disk; empty for one inside an archive. */
		std::filesystem::path Path;
		std::shared_ptr<const FTextureArchive> Archive;
		uint32 Entry = 0;

		/** Its path as the log gives it, one inside an archive after the archive's own. */
		WELTALLCORE_API std::string Name() const;
		/**
		 * The file at Relative ("p/one.webp", "../q/two.webp") from this one's folder. None when an archive has no such file; one
		 * on disk may not be there (Exists).
		 */
		WELTALLCORE_API std::optional<FTextureFile> Beside(std::string_view Relative) const;
		WELTALLCORE_API bool Exists() const;
		/** Its bytes, on any thread Report may be called on. None, with a warning, when it lies in a linked folder, cannot be read, or is more than MostBytes. */
		WELTALLCORE_API std::optional<std::vector<uint8>> Read(const std::filesystem::path& Root, int64 MostBytes, const FReportLine& Report) const;
	};

	/** A file found and its path from the textures folder, its folders (an archive counting as one) divided by '/'. */
	struct FFoundTextureFile
	{
		FTextureFile File;
		std::string Within;
	};

	/**
	 * Gives Take every file below the folder, those inside zip archives there too, but the originals, those hidden or in a
	 * hidden folder and what macOS adds to its archives. In a fixed order: by path, an archive's files at its place in the
	 * order the archive has them. A linked folder in it is passed over with a warning; so is a linked pack that OpenLinked
	 * cannot open.
	 */
	WELTALLCORE_API void FindTextureFiles(const std::filesystem::path& Folder, const std::filesystem::path& Root, const FOpenLinkedPack& OpenLinked,
		const FReportLine& Report, const std::function<void(FFoundTextureFile&&)>& Take);

	/** The keys the names of the PNGs in a folder and those in it end with (AssetKeyOfName). */
	WELTALLCORE_API std::vector<uint64> TextureKeysBelow(const std::filesystem::path& Folder);
}
