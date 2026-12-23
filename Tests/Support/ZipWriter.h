#pragma once

#include "Foundation/Types.h"

#include <string>
#include <string_view>
#include <vector>

namespace Weltall::Testing
{
	struct FZipped
	{
		std::string Name;
		std::vector<uint8> Bytes;
		/** Deflate's own bytes for them, for a file packed so. */
		std::vector<uint8> Packed{};
		uint16 Method = 0;
		uint16 Flags = 0;
	};

	/** A zip of the files; with bLarge every size, place and count is written as archives of more than 4 GB write theirs. */
	std::vector<uint8> MakeZip(const std::vector<FZipped>& Files, bool bLarge = false, std::string_view Comment = {});
}
