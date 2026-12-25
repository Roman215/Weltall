#pragma once

#include "Foundation/Result.h"

#include <filesystem>
#include <optional>
#include <span>

namespace Weltall
{
	struct FFolderMove
	{
		std::filesystem::path From;
		std::filesystem::path To;
	};

	/**
	 * Folders moved on their drive, all of them or, with an error, none: what had moved is put back. One that is not there is
	 * passed over. Where To is there already, From's files join it; none is replaced, and one whose name is taken stays in From.
	 * A folder with a relative link, which would lead elsewhere from the new place, is not moved.
	 */
	WELTALLCORE_API std::optional<FError> MoveFolders(std::span<const FFolderMove> Moves);
}
