#pragma once

#include "Foundation/Report.h"

#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace Weltall
{
	/**
	 * The log of the program's run, in a file the player can send with a report: each line is in the file as soon as it is
	 * written, whatever becomes of the program after it.
	 */
	class FLogFile
	{
	public:
		/** Starts the log anew in Folder. The one there is kept under a name with the date, and those kept so for some days are removed. */
		WELTALLCORE_API explicit FLogFile(const std::filesystem::path& Folder);

		const std::filesystem::path& File() const { return Path; }

		/** A line with the time before it; from any thread. */
		WELTALLCORE_API void Write(EReport Kind, const std::string& Line);

	private:
		std::filesystem::path Path;
		std::mutex Writing;
		std::ofstream Stream;
	};
}
