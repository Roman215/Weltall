#include "Host/PlayerFolders.h"

#include "Foundation/FolderMoves.h"
#include "Foundation/FolderNames.h"
#include "Foundation/PathText.h"
#include "Host/PortableProfile.h"

#include <array>
#include <cstdlib>
#include <system_error>

namespace Weltall
{
	namespace
	{
		constexpr const char* SharedName = "Romasters";
		constexpr const char* ProgramName = "Weltall";
		constexpr const char* SavesName = "Saves";
		constexpr const char* PortableName = "Portable";

#if !defined(_WIN32) && !defined(__APPLE__)
		/** An XDG base folder: its variable's, or its default in the user's home folder. */
		std::filesystem::path XdgFolder(const char* Variable, const std::filesystem::path& Default)
		{
			const char* Folder = std::getenv(Variable);
			return Folder != nullptr && *Folder != '\0' ? std::filesystem::path(Folder) : Default;
		}
#endif

		/** The profile in the folder Name of the folders the system keeps programs' data in. */
		FPlayerProfile ProfileIn(const std::filesystem::path& Base, const std::filesystem::path& Name)
		{
#if defined(_WIN32)
			const std::filesystem::path Folder = Base / Name;
			return {Folder, Folder / SavesName};
#elif defined(__APPLE__)
			const std::filesystem::path Folder = Base / "Library" / "Application Support" / Name;
			return {Folder, Folder / SavesName};
#else
			return {XdgFolder("XDG_CONFIG_HOME", Base / ".config") / Name, XdgFolder("XDG_DATA_HOME", Base / ".local" / "share") / Name / SavesName};
#endif
		}

		FPlayerProfile SharedProfile(const std::filesystem::path& Base)
		{
			return ProfileIn(Base, std::filesystem::path(SharedName) / ProgramName);
		}
	}

	std::filesystem::path FPlayerProfile::SettingsFile() const
	{
		return Settings / "Settings.txt";
	}

	std::filesystem::path FPlayerProfile::States() const
	{
		return Saves.parent_path() / "States";
	}

	std::filesystem::path FPlayerProfile::Achievements() const
	{
		return Settings / "RetroAchievements";
	}

	FPlayerProfile UserProfile(const std::filesystem::path& Base)
	{
		const FPlayerProfile Shared = SharedProfile(Base);
		const FPlayerProfile Before = ProfileIn(Base, ProgramName);
		std::error_code Error;
		// Every start writes the settings' file. Without one, the shared folder holds at most the engine's own files.
		const bool bUsed = std::filesystem::exists(Shared.SettingsFile(), Error);
		const bool bBefore = std::filesystem::is_directory(Before.Settings, Error) || std::filesystem::is_directory(Before.Saves.parent_path(), Error);
		return !bUsed && bBefore ? Before : Shared;
	}

	FPlayerProfile MovedUserProfile(const std::filesystem::path& Base, const FReportLine& Report)
	{
		const FPlayerProfile User = UserProfile(Base);
		const FPlayerProfile Shared = SharedProfile(Base);
		if (User.Settings == Shared.Settings)
		{
			return Shared;
		}
		// On Linux the settings and the saves are in two folders.
		const std::array<FFolderMove, 2> Moves{{{User.Settings, Shared.Settings}, {User.Saves.parent_path(), Shared.Saves.parent_path()}}};
		const std::optional<FError> Failed = MoveFolders(Moves);
		if (Report)
		{
			Report(Failed ? EReport::Warning : EReport::Note,
				Failed ? "The settings and saves stay where they are for this run: " + Failed->Message
					   : "The settings and saves moved from " + PathText(User.Settings) + " to " + PathText(Shared.Settings));
		}
		return Failed ? User : Shared;
	}

	FPlayerProfile ProfileOfProgram(const std::filesystem::path& Program, const std::filesystem::path& Base, const FReportLine& Report)
	{
		const std::filesystem::path Portable = Program / PortableName;
		std::error_code Error;
		if (!std::filesystem::is_directory(Portable, Error))
		{
			return MovedUserProfile(Base, Report);
		}
		const FPlayerProfile User = UserProfile(Base);
		if (const std::optional<FError> Failed = ImportPortableProfile(Portable, User.SettingsFile(), User.Saves))
		{
			if (Report)
			{
				Report(EReport::Warning, "Portable profile import failed. Using the user profile for this run: " + Failed->Message);
			}
			return User;
		}
		return {Portable, Portable / SavesName, true};
	}

	std::filesystem::path ModsFolderBeside(const std::filesystem::path& Games)
	{
		return FolderIgnoringCase(Games.parent_path(), "Mods");
	}

	std::filesystem::path AssetsFolderBeside(const std::filesystem::path& Games)
	{
		return FolderIgnoringCase(Games.parent_path(), "Assets");
	}
}
