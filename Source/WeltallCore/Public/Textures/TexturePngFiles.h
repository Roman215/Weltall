#pragma once

#include "Foundation/Report.h"
#include "Foundation/Types.h"

#include <filesystem>
#include <span>
#include <string_view>

namespace Weltall
{
	/**
	 * Whether File lies below Root, which is canonical already, with no link between Root and it: a mod folder cannot
	 * redirect a write or a read. Root itself may be reached through links.
	 */
	WELTALLCORE_API bool IsSafeTexturePath(const std::filesystem::path& File, const std::filesystem::path& Root);

	/** Root as IsSafeTexturePath expects it, empty when it cannot be resolved. */
	WELTALLCORE_API std::filesystem::path CanonicalTextureRoot(const std::filesystem::path& Root);

	/** Makes the folder and those above it that are missing; false when it cannot. */
	WELTALLCORE_API bool MakeTextureFolder(const std::filesystem::path& Folder);

	/** Writes the bytes under Partial and gives it File's name, which replaces a file there only with bReplace; false, Partial removed, when it cannot. */
	WELTALLCORE_API bool PublishTextureFile(const std::filesystem::path& File, const std::filesystem::path& Partial, std::span<const uint8> Bytes, bool bReplace);

	/** Writes a list kept beside textures, a new file put in the old one's place; false when it cannot, or a link leads elsewhere. */
	WELTALLCORE_API bool WriteTextureList(const std::filesystem::path& File, const std::filesystem::path& Root, std::string_view Text);

	/**
	 * Saves RGBA pixels as a PNG beside a partial file of its own, published under File only when no file has that
	 * name: an existing original or edit is never replaced. With bFolderSafe, the caller has checked File's folder with
	 * IsSafeTexturePath, and only the two names are checked not to be links. Any thread Report may be called on.
	 */
	WELTALLCORE_API bool WriteTexturePng(const std::filesystem::path& File, const std::filesystem::path& Root, std::span<const uint8> Rgba, int32 Width, int32 Height,
		const FReportLine& Report, bool bFolderSafe = false);
}
