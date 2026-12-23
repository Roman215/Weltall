#include "Host/LogFile.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <chrono>
#include <string>
#include <system_error>
#include <vector>

using namespace Weltall;

namespace
{
	/** The logs kept in a folder from the runs before. */
	std::vector<std::filesystem::path> Kept(const std::filesystem::path& Folder)
	{
		std::vector<std::filesystem::path> Files;
		std::error_code Error;
		for (const std::filesystem::directory_entry& Entry : std::filesystem::directory_iterator(Folder, Error))
		{
			if (Entry.path().filename().string().starts_with("Weltall-backup-"))
			{
				Files.push_back(Entry.path());
			}
		}
		return Files;
	}
}

TEST_CASE("The log is in its file line by line, and the run before it is kept some days under a name with the date", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallLog");
	const std::filesystem::path Logs = Folder.Path / "Logs";
	Folder.Put("Logs/Weltall-backup-2020.01.01-00.00.00.log", "old");
	Folder.Put("Logs/mine.log", "the player's");
	std::error_code Error;
	for (const char* Name : {"Weltall-backup-2020.01.01-00.00.00.log", "mine.log"})
	{
		std::filesystem::last_write_time(Logs / Name, std::filesystem::file_time_type::clock::now() - std::chrono::hours(24 * 30), Error);
		REQUIRE_FALSE(Error);
	}
	{
		FLogFile Log(Logs);
		CHECK(Log.File() == Logs / "Weltall.log");
		CHECK(Kept(Logs).empty());
		CHECK(Folder.Read("Logs/mine.log") == "the player's");
		Log.Write(EReport::Note, "The first run");
		Log.Write(EReport::Error, "It stopped");
		// Written already, the log still open.
		const std::string Text = Folder.Read("Logs/Weltall.log");
		CHECK(Text.find("] The first run\n") != std::string::npos);
		CHECK(Text.find("] Error: It stopped\n") != std::string::npos);
	}
	FLogFile Next(Logs);
	Next.Write(EReport::Warning, "The second run");
	CHECK(Folder.Read("Logs/Weltall.log").find("The first run") == std::string::npos);
	const std::vector<std::filesystem::path> Before = Kept(Logs);
	REQUIRE(Before.size() == 1);
	CHECK(Folder.Read("Logs/" + Before[0].filename().string()).find("The first run") != std::string::npos);
}
