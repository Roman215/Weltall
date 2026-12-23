#pragma once

#include "Foundation/Types.h"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace Weltall
{
	/**
	 * The text of a file an editor may have written, as UTF-8 without a byte order mark: UTF-8 as it stands, or UTF-16
	 * where its mark says so.
	 */
	WELTALLCORE_API std::string WrittenText(std::span<const uint8> Bytes);

	/**
	 * The path a file's text names, whatever program wrote it: UTF-8 where the name is that, else in the system's own
	 * characters.
	 */
	WELTALLCORE_API std::filesystem::path NamedPath(std::string_view Name);
}
