#pragma once

#include "Foundation/Report.h"

#include <filesystem>

namespace Weltall
{
	/** Where a player's settings, saves and save states are kept. */
	struct FPlayerProfile
	{
		/** The folder of the settings' file. */
		std::filesystem::path Settings;
		std::filesystem::path Saves;
		/** In the program's own folder, where everything else the program writes belongs then. */
		bool bPortable = false;

		WELTALLCORE_API std::filesystem::path SettingsFile() const;
		/** The save states' folder: beside the saves'. */
		WELTALLCORE_API std::filesystem::path States() const;
		/** The folder of the player's account at RetroAchievements and the pictures fetched from there: beside the settings' file. */
		WELTALLCORE_API std::filesystem::path Achievements() const;
	};

	/**
	 * A desktop user's profile, in the folder Romasters' ports share where the system keeps programs' data. One made before
	 * they shared it (up to 1.1.0) is beside that folder until MovedUserProfile. Base is Windows' folder of local
	 * application data, and the user's home folder elsewhere (Linux keeps to XDG's variables where they are set).
	 */
	WELTALLCORE_API FPlayerProfile UserProfile(const std::filesystem::path& Base);

	/** UserProfile's, moved into the shared folder first where it is still beside it. Where it cannot move, reported, it is used as it is. */
	WELTALLCORE_API FPlayerProfile MovedUserProfile(const std::filesystem::path& Base, const FReportLine& Report);

	/**
	 * The profile of a program in the folder Program: its folder Portable where the player made one, which the user's
	 * profile is copied into on first use (PortableProfile.h); the user's own (MovedUserProfile) where there is none, or,
	 * reported, where it could not be copied.
	 */
	WELTALLCORE_API FPlayerProfile ProfileOfProgram(const std::filesystem::path& Program, const std::filesystem::path& Base, const FReportLine& Report);

	/** The folders beside Games that the player fills, whatever the case of their letters (FolderIgnoringCase). */
	WELTALLCORE_API std::filesystem::path ModsFolderBeside(const std::filesystem::path& Games);
	WELTALLCORE_API std::filesystem::path AssetsFolderBeside(const std::filesystem::path& Games);
}
