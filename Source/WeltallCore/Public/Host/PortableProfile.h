#pragma once

#include "Foundation/Result.h"

#include <filesystem>
#include <optional>

namespace Weltall
{
	/** Copies a desktop profile into an existing portable folder once, keeping any files already there. */
	WELTALLCORE_API std::optional<FError> ImportPortableProfile(const std::filesystem::path& Portable, const std::filesystem::path& Settings,
		const std::filesystem::path& Saves);
}
