#pragma once

#include "Foundation/Report.h"
#include "Mods/GameMods.h"

#include <array>
#include <filesystem>

namespace Weltall
{
	class FPerfectWorksSubtitles;
	struct FMenuMods;
	struct FPlayerSettings;

	/**
	 * The player's mods, found in the Mods folder beside Games as the game starts, their files given to the discs as the
	 * settings chose then: a change in the options applies from the next start.
	 */
	class FPlayerMods
	{
	public:
		/** The mods beside InGames, used as Settings choose. */
		WELTALLCORE_API FPlayerMods(std::filesystem::path InGames, const FPlayerSettings& Settings, FReportLine InReport);

		/** The Mods folder, as the player made it. */
		WELTALLCORE_API std::filesystem::path Folder() const;

		/** Every disc found so far given the mods' files the game started with: at the start, and after the discs are looked for again. */
		WELTALLCORE_API void GiveTo(const FGameLibrary& Library) const;

		/**
		 * Perfect Works and the Italian translation's patch looked for again after one was added during play, where none was
		 * found before: the options offer it at once, the game takes it from the next start. A mod found stays the one the
		 * game reads until then.
		 */
		WELTALLCORE_API void FindAgain();

		/** What the options screen shows of the mods. */
		WELTALLCORE_API FMenuMods MenuMods() const;
		/** Perfect Works Build's movie subtitles of each disc, null where the mod gives none. */
		WELTALLCORE_API std::array<const FPerfectWorksSubtitles*, 2> PerfectWorksSubtitles() const;
		/** Whether the game plays with Perfect Works Build. */
		bool UsesPerfectWorks() const { return InUse.bEnabled; }
		/** Whether it plays with the Italian translation's patch. */
		bool UsesItalian() const { return ItalianInUse.bEnabled; }

	private:
		void ReportItalian() const;
		void ReportPerfectWorks() const;
		void Tell(EReport Kind, const std::string& Line) const;

		std::filesystem::path Games;
		FReportLine Report;
		FFoundMods Found;
		FPerfectWorksOptions InUse;
		FItalianOptions ItalianInUse;
	};
}
