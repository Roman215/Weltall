#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Weltall
{
	/**
	 * A texture pack's zip read where the player keeps it, outside the game's folders: a small file in the textures folder,
	 * named after the zip with LinkedPackExtension in place of its ".zip", holds what the host opens it by.
	 */
	struct FLinkedTexturePack
	{
		/** The host's own name for the zip (on Android the address its file picker gave). */
		std::string Address;
		/** The zip's size when it was added. */
		uint64 Bytes = 0;

		bool operator==(const FLinkedTexturePack&) const = default;
	};

	inline constexpr std::string_view LinkedPackExtension = ".zip.link";

	/** Opens a linked pack's zip by its address, on the thread that looks for the packs. */
	using FOpenLinkedPack = std::function<TResult<std::unique_ptr<IByteSource>>(const std::string& Address)>;

	/** The link a file holds; none when it cannot be read or is no link. */
	WELTALLCORE_API std::optional<FLinkedTexturePack> ReadLinkedPack(const std::filesystem::path& File);
	/** Writes a link, one of the same name replaced; false when it cannot be written whole. */
	WELTALLCORE_API bool WriteLinkedPack(const std::filesystem::path& File, const FLinkedTexturePack& Link);
}
