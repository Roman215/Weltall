#pragma once

#include "Field/EventContext.h"
#include "Foundation/Report.h"
#include "Foundation/Result.h"
#include "Story/ExpansionTrial.h"

#include <future>
#include <string>
#include <vector>

namespace Weltall
{
	class FCdImage;
	class FGameFileIndex;
	class FStoryLibrary;

	/**
	 * The Disc 2 expansions of a story library tried on the disc a game reads its files from (TryExpansion), on a thread of
	 * their own so that the game never waits for it: as the game takes what each found, it is reported and kept in the
	 * library, where the Modding page reads which expansions have documents for another disc.
	 */
	class FExpansionTrials
	{
	public:
		explicit FExpansionTrials(FReportLine InReport) : Report(std::move(InReport)) {}
		FExpansionTrials(const FExpansionTrials&) = delete;
		FExpansionTrials& operator=(const FExpansionTrials&) = delete;
		/** Waits for a trial that is running: it reads the library and the disc. */
		WELTALLCORE_API ~FExpansionTrials();

		/**
		 * Tries Library's playable expansions on Image and Index, with the player's settings Options, unless they were last
		 * tried on Image; a trial still running is waited for and taken first. Library must outlive the trial, whose thread
		 * reads a copy of Image without the player's Assets, whose store is the game's.
		 */
		WELTALLCORE_API void Start(FStoryLibrary& Library, const FCdImage& Image, const FGameFileIndex& Index, const FEventOptions& Options);

		/** Takes a trial that has finished: what it found reported and kept in the library; false where none has. */
		WELTALLCORE_API bool Take();

	private:
		struct FTried
		{
			std::string Folder;
			TResult<FExpansionTrial> Trial;
		};

		void Keep(std::vector<FTried> Tried);

		FReportLine Report;
		FStoryLibrary* Library = nullptr;
		const FCdImage* TriedOn = nullptr;
		std::future<std::vector<FTried>> Running;
	};
}
