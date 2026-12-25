#pragma once

#include "Foundation/Result.h"

#include <filesystem>
#include <optional>

namespace Weltall
{
	/**
	 * Copies a desktop profile into an existing portable folder once, keeping any files already there. With an error the
	 * folder is as it was: the profile goes on in its own place, and what it holds by the next import is copied then.
	 */
	WELTALLCORE_API std::optional<FError> ImportPortableProfile(const std::filesystem::path& Portable, const std::filesystem::path& Settings,
		const std::filesystem::path& Saves);
}
