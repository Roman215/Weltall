#pragma once

#include "Media/DiscIdentification.h"
#include "Media/DiscModFiles.h"
#include "Media/Iso9660.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace Weltall
{
	class FGameLibrary;
}

namespace Weltall::Testing
{
	/** The player's discs in the Games folder, scanned once per test process. */
	const FGameLibrary& GamesLibrary();

	/**
	 * The player's disc of a given release from the Games folder, or null when it is not there.
	 * The folder is scanned once per test process.
	 */
	const FIso9660* FindDisc(EDiscRelease Release);

	/** The text of a CUE sheet, for any folder, that names the Games folder's disc of a release where it lies. */
	std::string SheetOfDisc(EDiscRelease Release);

	/**
	 * A translation's disc of a release from the folder the environment variable WELTALL_PATCHED_GAMES names (copies of
	 * the player's discs that a translation's patch made, kept apart from Games, where they would play in place of the
	 * originals), or null when the variable or the disc is not there. The folder is scanned once per test process.
	 */
	const FIso9660* FindPatchedDisc(EDiscRelease Release);

	/** The folder WELTALL_PATCHED_GAMES names, if it names one. */
	std::optional<std::filesystem::path> PatchedGamesFolder();

	/**
	 * The Italian translation's disc of a release (English voices, US commands) from the folder WELTALL_ITALIAN_GAMES
	 * names, kept apart from the French discs, which play as the same releases; or null.
	 */
	const FIso9660* FindItalianDisc(EDiscRelease Release);

	/** The same with the Japanese commands, from the folder WELTALL_ITALIAN_JP_GAMES names; or null. */
	const FIso9660* FindItalianJapaneseCommandsDisc(EDiscRelease Release);

	/** The Brazilian Portuguese translation's disc of a release from the folder WELTALL_BRAZILIAN_GAMES names; or null. */
	const FIso9660* FindBrazilianDisc(EDiscRelease Release);

	/** The Russian translation's disc of a release from the folder WELTALL_RUSSIAN_GAMES names; or null. */
	const FIso9660* FindRussianDisc(EDiscRelease Release);

	/** The German translation's disc of a release from the folder WELTALL_GERMAN_GAMES names; or null. */
	const FIso9660* FindGermanDisc(EDiscRelease Release);

	/**
	 * A disc of a release that a mod's own patcher made from the player's (new files, the undub's movies and subtitles, the
	 * Japanese commands, the text's speed), from the folder WELTALL_MODDED_GAMES names; or null.
	 */
	const FIso9660* FindModdedDisc(EDiscRelease Release);

	/** The disc of a release patched by the System ID mod from the folder WELTALL_SYSTEM_ID_GAMES names; or null. */
	const FIso9660* FindSystemIdDisc(EDiscRelease Release);
	/** That folder's discs; null when the variable is not there. */
	const FGameLibrary* SystemIdLibrary();

	/** The folder WELTALL_ITALIAN_PATCH names, a Mods folder holding the Italian translation's patch and movie patches, if it names one. */
	std::optional<std::filesystem::path> ItalianPatchMods();

	/** A mod's files given to a disc's image while it lives, the image's own again after (other tests share the disc). */
	struct FModFilesGiven
	{
		FModFilesGiven(const FIso9660& InDisc, std::shared_ptr<const FDiscModFiles> Files) : Disc(InDisc) { Disc.Image().SetModFiles(std::move(Files)); }
		~FModFilesGiven() { Disc.Image().SetModFiles(nullptr); }
		FModFilesGiven(const FModFilesGiven&) = delete;
		FModFilesGiven& operator=(const FModFilesGiven&) = delete;

		const FIso9660& Disc;
	};
}

/**
 * Leaves the current test, naming the missing disc, unless the release is present; CTest then reports it as skipped by the
 * words of the warning (Tests/CMakeLists.txt). Catch2's own SKIP needs the exceptions the build turns off, and ends the run.
 */
#define REQUIRE_DISC(Variable, Release)                                                       \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindDisc(Release);         \
	if (Variable == nullptr)                                                                  \
	{                                                                                         \
		WARN("disc not found in Games/: " #Release);                                          \
		return;                                                                               \
	}

/**
 * Leaves the current test with a warning naming the missing disc unless WELTALL_PATCHED_GAMES's folder holds a
 * translation's disc of the release: those discs are optional.
 */
#define REQUIRE_PATCHED_DISC(Variable, Release)                                               \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindPatchedDisc(Release);  \
	if (Variable == nullptr)                                                                  \
	{                                                                                         \
		WARN("patched disc not found (WELTALL_PATCHED_GAMES): " #Release);                    \
		return;                                                                               \
	}

/** As REQUIRE_PATCHED_DISC, for the Italian translation's discs in WELTALL_ITALIAN_GAMES's folder. */
#define REQUIRE_ITALIAN_DISC(Variable, Release)                                               \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindItalianDisc(Release);  \
	if (Variable == nullptr)                                                                  \
	{                                                                                         \
		WARN("Italian disc not found (WELTALL_ITALIAN_GAMES): " #Release);                    \
		return;                                                                               \
	}

/** As REQUIRE_ITALIAN_DISC, for its discs with the Japanese commands in WELTALL_ITALIAN_JP_GAMES's folder. */
#define REQUIRE_ITALIAN_JP_DISC(Variable, Release)                                                        \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindItalianJapaneseCommandsDisc(Release); \
	if (Variable == nullptr)                                                                             \
	{                                                                                                    \
		WARN("Italian disc with the Japanese commands not found (WELTALL_ITALIAN_JP_GAMES): " #Release); \
		return;                                                                                          \
	}

/** As REQUIRE_PATCHED_DISC, for a mod's patched discs in WELTALL_MODDED_GAMES's folder. */
#define REQUIRE_MODDED_DISC(Variable, Release)                                               \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindModdedDisc(Release);  \
	if (Variable == nullptr)                                                                 \
	{                                                                                        \
		WARN("modded disc not found (WELTALL_MODDED_GAMES): " #Release);                     \
		return;                                                                              \
	}

/** As REQUIRE_PATCHED_DISC, for the System ID mod's discs in WELTALL_SYSTEM_ID_GAMES's folder. */
#define REQUIRE_SYSTEM_ID_DISC(Variable, Release)                                               \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindSystemIdDisc(Release);   \
	if (Variable == nullptr)                                                                    \
	{                                                                                           \
		WARN("System ID disc not found (WELTALL_SYSTEM_ID_GAMES): " #Release);                  \
		return;                                                                                 \
	}

/** As REQUIRE_PATCHED_DISC, for the Brazilian Portuguese translation's discs in WELTALL_BRAZILIAN_GAMES's folder. */
#define REQUIRE_BRAZILIAN_DISC(Variable, Release)                                               \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindBrazilianDisc(Release);  \
	if (Variable == nullptr)                                                                    \
	{                                                                                           \
		WARN("Brazilian disc not found (WELTALL_BRAZILIAN_GAMES): " #Release);                  \
		return;                                                                                 \
	}

/** As REQUIRE_PATCHED_DISC, for the Russian translation's discs in WELTALL_RUSSIAN_GAMES's folder. */
#define REQUIRE_RUSSIAN_DISC(Variable, Release)                                                 \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindRussianDisc(Release);    \
	if (Variable == nullptr)                                                                    \
	{                                                                                           \
		WARN("Russian disc not found (WELTALL_RUSSIAN_GAMES): " #Release);                      \
		return;                                                                                 \
	}

/** As REQUIRE_PATCHED_DISC, for the German translation's discs in WELTALL_GERMAN_GAMES's folder. */
#define REQUIRE_GERMAN_DISC(Variable, Release)                                                 \
	const ::Weltall::FIso9660* Variable = ::Weltall::Testing::FindGermanDisc(Release);    \
	if (Variable == nullptr)                                                                    \
	{                                                                                           \
		WARN("German disc not found (WELTALL_GERMAN_GAMES): " #Release);                      \
		return;                                                                                 \
	}
