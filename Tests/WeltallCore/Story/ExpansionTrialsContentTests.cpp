#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Mods/ExpansionMods.h"
#include "Story/ExpansionTrials.h"
#include "Story/StoryLibrary.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

using namespace Weltall;

// The expansions tried on the game's disc beside the running game, which takes what they came to between its frames.

namespace
{
	FGameFileIndex ReadIndex(const FIso9660& Disc)
	{
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		return std::move(*Index);
	}

	/** Waits for the trial, as the game's frames would, for at most a minute. */
	bool Taken(FExpansionTrials& Trials)
	{
		for (int32 Wait = 0; Wait < 6000; ++Wait)
		{
			if (Trials.Take())
			{
				return true;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		return false;
	}
}

TEST_CASE("The expansions tried beside the game keep their documents for another disc and report each", "[Story][Content]")
{
	REQUIRE_DISC(First, EDiscRelease::UsaDisc1);
	REQUIRE_DISC(Second, EDiscRelease::UsaDisc2);
	const FGameFileIndex FirstIndex = ReadIndex(*First);
	const FGameFileIndex SecondIndex = ReadIndex(*Second);
	const std::filesystem::path Mods = std::filesystem::temp_directory_path() / "WeltallExpansionTrials";
	std::error_code Error;
	std::filesystem::remove_all(Mods, Error);
	std::filesystem::create_directories(Mods);
	std::filesystem::copy(WELTALL_EXAMPLES_DIR, Mods / std::string(ExamplesFolder), std::filesystem::copy_options::recursive, Error);
	REQUIRE_FALSE(Error);
	auto Own = FStoryPacks::Read(WELTALL_STORY_DIR);
	REQUIRE(Own);
	FStoryLibrary Library(std::move(*Own), FindExpansionMods(Mods));
	REQUIRE(Library.Expansions().size() == 1);
	const FStoryLibrary::FExpansion& Examples = Library.Expansions().front();
	std::vector<std::pair<EReport, std::string>> Lines;
	FExpansionTrials Trials([&](EReport Kind, const std::string& Line) { Lines.emplace_back(Kind, Line); });

	// On the second disc alone, the Mass Driver's three maps of their own are built on maps only the first disc holds.
	CHECK_FALSE(Trials.Take());
	Trials.Start(Library, Second->Image(), SecondIndex, FEventOptions());
	REQUIRE(Taken(Trials));
	CHECK(Examples.ForAnotherDisc.size() == 3);
	CHECK(Lines.size() == 3);
	CHECK(Lines.front().first == EReport::Warning);

	// Tried on the same disc again, nothing runs; on the first, which a game reads its files from once it has it, all fit.
	Trials.Start(Library, Second->Image(), SecondIndex, FEventOptions());
	CHECK_FALSE(Trials.Take());
	Trials.Start(Library, First->Image(), FirstIndex, FEventOptions());
	REQUIRE(Taken(Trials));
	CHECK(Examples.ForAnotherDisc.empty());
	REQUIRE(Lines.size() == 4);
	CHECK(Lines.back().first == EReport::Note);
	std::filesystem::remove_all(Mods, Error);
}
