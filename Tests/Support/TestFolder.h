#pragma once

#include "Foundation/Types.h"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace Weltall::Testing
{
	/** A fresh, empty folder of a test's own among the temporary files, gone with it. */
	class FTestFolder
	{
	public:
		explicit FTestFolder(const char* Name);
		~FTestFolder();
		FTestFolder(const FTestFolder&) = delete;
		FTestFolder& operator=(const FTestFolder&) = delete;

		const std::filesystem::path Path;

		/** Writes a file at Relative with the folders it is in; the test ends where it cannot be written. */
		void Put(const std::filesystem::path& Relative, std::string_view Text) const;
		/** The file at Relative, "(none)" where there is none. */
		std::string Read(const std::filesystem::path& Relative) const;
	};
}
