#pragma once

#include <filesystem>
#include <string>

namespace SdlKit
{
	/** Beside the program's log Log, the file a crash on Windows leaves with the state of the program's threads; it takes the last one's place. */
	std::filesystem::path CrashDumpOf(const std::filesystem::path& Log);

	/**
	 * From now on a crash of the program writes into Log, the file its log is in, how it ended and the calls that led there, as
	 * places in the program which its symbols turn into source lines. On Windows it leaves CrashDumpOf(Log) too and tells
	 * the player Message; elsewhere the system's own ways with a crash follow.
	 */
	void ReportCrashes(const std::filesystem::path& Log, const std::string& Title, const std::string& Message);
}
