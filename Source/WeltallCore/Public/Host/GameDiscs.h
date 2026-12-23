#pragma once

#include "Foundation/Report.h"
#include "Media/DiscLanguage.h"
#include "Media/GameLibrary.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace Weltall
{
	/**
	 * The player's discs, found in the Games folder beside the game when it starts, and on a computer in the folder the
	 * player chose besides it (the settings' disc folder), where they lie.
	 */
	class FGameDiscs
	{
	public:
		/**
		 * The discs found in InGames and its subfolders and in the folder DiscFolder names (ChosenDiscFolder reads it, from
		 * InProgram where it is written relative); no such folder where the discs are copied into Games instead. Language is the
		 * one whose discs play where they are there; Automatic leaves it to the discs.
		 */
		WELTALLCORE_API FGameDiscs(std::filesystem::path InGames, std::filesystem::path InProgram, std::string DiscFolder, FReportLine InReport,
			EDiscLanguage Language = EDiscLanguage::Automatic);

		/** The settings' disc folder changed: looks in the folders again where it names another than the one looked in last. */
		WELTALLCORE_API void FollowDiscFolder(const std::string& DiscFolder);

		/** Looks in the folders again: discs not found before are added, the ones found stay (the game may be reading them). */
		WELTALLCORE_API void Rescan();

		const std::filesystem::path& Games() const { return GamesFolder; }
		/** The disc folder the player chose, looked in after Games; empty when there is none. */
		WELTALLCORE_API std::filesystem::path Chosen() const;

		/** What was found, and the notes on the rest. */
		const FGameLibrary& Library() const { return Discs; }

		/** The disc the game powers on from: the first, or the second when it is the only one; null when neither is there. */
		WELTALLCORE_API const FIso9660* StartDisc() const;
		/** The second disc beside the first; null where either is missing. */
		WELTALLCORE_API const FIso9660* OtherDisc() const;

	private:
		/** Games and the chosen folder, the discs of the first played before copies alike in the second. */
		FGameLibrary Scan() const;
		void ReportFound() const;

		std::filesystem::path GamesFolder;
		std::filesystem::path Program;
		std::string Setting;
		FReportLine Report;
		FGameLibrary Discs;
		/** The chosen folder as last looked in. */
		std::filesystem::path Scanned;
	};
}
