#include "Host/PortableProfile.h"

#include "Foundation/FolderMoves.h"
#include "Foundation/Types.h"

#include <array>
#include <chrono>
#include <fstream>
#include <string>
#include <system_error>
#include <thread>

namespace Weltall
{
	namespace
	{
		namespace fs = std::filesystem;

		constexpr const char* MarkerName = ".profile-imported";
		// Windows moves no folder while another program has a file in it open, as a virus scanner has the new ones.
		constexpr int32 MoveTries = 20;
		constexpr std::chrono::milliseconds MoveWait{100};

		FError FileError(const char* Action, const fs::path& Path, const std::error_code& Error)
		{
			const auto Name = Path.generic_u8string();
			return MakeError(std::string(Action) + " " + std::string(Name.begin(), Name.end()) + ": " + Error.message());
		}

		/** Whether the portable folder has a file, or a folder, of its own at Place; an error where it has the other. */
		TResult<bool> IsThere(const fs::path& Place, bool bFolder)
		{
			std::error_code Error;
			const auto Status = fs::symlink_status(Place, Error);
			if (Error && Error != std::errc::no_such_file_or_directory) return FileError("cannot inspect", Place, Error);
			if (!fs::exists(Status)) return false;
			if (fs::is_directory(Place, Error) != bFolder)
			{
				return FileError("cannot copy to", Place, std::make_error_code(bFolder ? std::errc::not_a_directory : std::errc::is_a_directory));
			}
			return true;
		}

		/** Copies Source to Copy, unless the portable folder has its own at Place. */
		std::optional<FError> CopyProfileFile(const fs::path& Source, const fs::path& Place, const fs::path& Copy)
		{
			const auto Own = IsThere(Place, false);
			if (!Own) return Own.Error();
			if (*Own) return std::nullopt;

			std::error_code Error;
			fs::create_directories(Copy.parent_path(), Error);
			if (Error) return FileError("cannot create", Copy.parent_path(), Error);
			if (!fs::copy_file(Source, Copy, Error)) return FileError("cannot copy", Source, Error);
			return std::nullopt;
		}

		std::optional<FError> CopyProfileFolder(const fs::path& Source, const fs::path& Place, const fs::path& Copy)
		{
			std::error_code Error;
			fs::recursive_directory_iterator Entry(Source, Error);
			if (Error == std::errc::no_such_file_or_directory) return std::nullopt;
			if (const auto Own = IsThere(Place, true); !Own) return Own.Error();
			for (; !Error && Entry != fs::recursive_directory_iterator(); Entry.increment(Error))
			{
				const auto& Path = Entry->path();
				const auto Name = Path.lexically_relative(Source);
				if (Entry->is_directory(Error))
				{
					if (const auto Own = IsThere(Place / Name, true); !Own) return Own.Error();
				}
				// Saves are written to .new first, then renamed when complete.
				else if (Entry->is_regular_file(Error) && Path.extension() != ".new")
				{
					if (auto Failed = CopyProfileFile(Path, Place / Name, Copy / Name)) return Failed;
				}
			}
			return Error ? std::optional<FError>(FileError("cannot read", Source, Error)) : std::nullopt;
		}

		/** Copies the profile into the folder Prepared, then moves the whole copy into place, or nothing. */
		std::optional<FError> ImportFiles(const fs::path& Portable, const fs::path& Settings, const fs::path& Saves, const fs::path& Prepared)
		{
			const fs::path Files = Prepared / "Files";
			const fs::path Complete = Prepared / "Complete";
			std::error_code Error;
			for (const fs::path& Folder : {Files, Complete})
			{
				fs::create_directories(Folder, Error);
				if (Error) return FileError("cannot create", Folder, Error);
			}
			const bool bHasSettings = fs::exists(Settings, Error);
			if (Error) return FileError("cannot inspect", Settings, Error);
			if (bHasSettings)
			{
				if (auto Failed = CopyProfileFile(Settings, Portable / Settings.filename(), Files / Settings.filename())) return Failed;
			}
			if (auto Failed = CopyProfileFolder(Saves, Portable / "Saves", Files / "Saves")) return Failed;
			if (auto Failed = CopyProfileFolder(Saves.parent_path() / "States", Portable / "States", Files / "States")) return Failed;

			std::ofstream Marker(Complete / MarkerName, std::ios::binary);
			Marker.close();
			if (!Marker) return MakeError("cannot write the portable profile import marker");

			// The marker last: an import cut off before it is made again.
			const std::array<FFolderMove, 2> Moves{{{Files, Portable}, {Complete, Portable}}};
			std::optional<FError> Failed = MoveFolders(Moves);
			for (int32 Try = 1; Failed && Try < MoveTries; ++Try)
			{
				std::this_thread::sleep_for(MoveWait);
				Failed = MoveFolders(Moves);
			}
			return Failed;
		}
	}

	std::optional<FError> ImportPortableProfile(const fs::path& Portable, const fs::path& Settings, const fs::path& Saves)
	{
		const fs::path Marker = Portable / MarkerName;
		std::error_code Error;
		const auto Status = fs::symlink_status(Marker, Error);
		if (Error && Error != std::errc::no_such_file_or_directory) return FileError("cannot inspect", Marker, Error);
		if (fs::is_regular_file(Status)) return std::nullopt;
		if (fs::exists(Status)) return MakeError("the portable profile import marker is unavailable");

		// An import cut off leaves its copy there, older than the profile by now.
		const fs::path Prepared = Portable / ".profile-import";
		fs::remove_all(Prepared, Error);
		if (Error) return FileError("cannot remove", Prepared, Error);
		auto Failed = ImportFiles(Portable, Settings, Saves, Prepared);
		fs::remove_all(Prepared, Error);
		return Failed;
	}
}
