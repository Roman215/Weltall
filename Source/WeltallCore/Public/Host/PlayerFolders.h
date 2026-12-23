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

		WELTALLCORE_API std::filesystem::path SettingsFile() const;
		/** The save states' folder: beside the saves'. */
		WELTALLCORE_API std::filesystem::path States() const;
	};

	/**
	 * A desktop user's profile, in the folders their system keeps programs' data in. Base is Windows' folder of local
	 * application data, and the user's home folder elsewhere (Linux keeps to XDG's variables where they are set).
	 */
	WELTALLCORE_API FPlayerProfile UserProfile(const std::filesystem::path& Base);

	/**
	 * The profile of a program in the folder Program: its folder Portable where the player made one, which User's is
	 * copied into on first use (PortableProfile.h), and User's own where there is none, or, reported, where it could not
	 * be copied.
	 */
	WELTALLCORE_API FPlayerProfile ProfileOfProgram(const std::filesystem::path& Program, const FPlayerProfile& User, const FReportLine& Report);

	/** The folders beside Games that the player fills, whatever the case of their letters (FolderIgnoringCase). */
	WELTALLCORE_API std::filesystem::path ModsFolderBeside(const std::filesystem::path& Games);
	WELTALLCORE_API std::filesystem::path AssetsFolderBeside(const std::filesystem::path& Games);
}
