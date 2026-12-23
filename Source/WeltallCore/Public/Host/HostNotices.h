#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace Weltall
{
	class FGameDiscs;
	struct FError;
	struct FTransferStatus;

	// What the host tells the player in place of the game, in their words (OptionsText.h), paragraphs with a blank line
	// between them.

	/**
	 * That no disc of the game was found: where the discs go, how to use another folder, and what was found. SettingsFile
	 * is the file that names the disc folder, for a computer without a folder dialog; null where a button opens one.
	 * bLooksAgain: the discs are looked for while the notice is up; otherwise its button Look again has them looked for.
	 */
	WELTALLCORE_API std::string DiscsMissingText(const FGameDiscs& Discs, const std::filesystem::path* SettingsFile, bool bLooksAgain = true);

	/** The same on a device that shows the game's folders in its Files app, and no paths (iOS), with the button Look again. */
	WELTALLCORE_API std::string DiscsMissingInFilesText(const FGameDiscs& Discs);

	/** The discs found, and the files not used with why; empty where there are none of either. */
	WELTALLCORE_API std::string DiscsFoundText(const FGameDiscs& Discs);

	/** Where the discs come in through the device's file picker: how far the copy is, which disc is still missing, and what was found. */
	WELTALLCORE_API std::string DiscsAddedText(const FTransferStatus& Status, const FGameDiscs& Discs);

	/**
	 * That the game stopped, or cannot start (bStarted false), and why; LogFile is where the log is, null where the player
	 * cannot reach it and a button saves a copy. Version is the port's.
	 */
	WELTALLCORE_API std::string GameStoppedText(const FError& Error, bool bStarted, const std::filesystem::path* LogFile, std::string_view Version);

	/** That the game crashed, which is made ready before it does: a report needs LogFile and CrashFile. */
	WELTALLCORE_API std::string GameCrashedText(const std::filesystem::path& LogFile, const std::filesystem::path& CrashFile, std::string_view Version);

	/** How that copy of the log went; empty until it did. */
	WELTALLCORE_API std::string LogSavedText(const FTransferStatus& Status);
}
