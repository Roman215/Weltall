#include "Host/PortableProfile.h"

#include "Foundation/WholeFiles.h"

#include <chrono>
#include <fstream>
#include <string>
#include <system_error>

namespace Weltall
{
	namespace
	{
		namespace fs = std::filesystem;

		FError FileError(const char* Action, const fs::path& Path, const std::error_code& Error)
		{
			const auto Name = Path.generic_u8string();
			return MakeError(std::string(Action) + " " + std::string(Name.begin(), Name.end()) + ": " + Error.message());
		}

		std::optional<FError> CopyProfileFile(const fs::path& Source, const fs::path& Target, const fs::path& Prepared)
		{
			std::error_code Error;
			const auto Existing = fs::symlink_status(Target, Error);
			if (Error && Error != std::errc::no_such_file_or_directory) return FileError("cannot inspect", Target, Error);
			if (fs::is_directory(Existing)) return FileError("cannot copy to", Target, std::make_error_code(std::errc::is_a_directory));
			if (fs::exists(Existing)) return std::nullopt;

			fs::create_directories(Target.parent_path(), Error);
			if (Error) return FileError("cannot create", Target.parent_path(), Error);
			if (!fs::copy_file(Source, Prepared, Error)) return FileError("cannot copy", Source, Error);
			const auto Published = PublishNewFile(Prepared, Target);
			return Published ? std::nullopt : std::optional<FError>(Published.Error());
		}

		std::optional<FError> CopyProfileFolder(const fs::path& Source, const fs::path& Target, const fs::path& Prepared)
		{
			std::error_code Error;
			fs::recursive_directory_iterator Entry(Source, Error);
			if (Error == std::errc::no_such_file_or_directory) return std::nullopt;
			for (; !Error && Entry != fs::recursive_directory_iterator(); Entry.increment(Error))
			{
				// Saves are written to .new first, then renamed when complete.
				const auto& Path = Entry->path();
				if (Entry->is_regular_file(Error) && Path.extension() != ".new")
				{
					if (auto Failed = CopyProfileFile(Path, Target / Path.lexically_relative(Source), Prepared)) return Failed;
				}
			}
			return Error ? std::optional<FError>(FileError("cannot read", Source, Error)) : std::nullopt;
		}

		std::optional<FError> ImportFiles(const fs::path& Portable, const fs::path& Settings, const fs::path& Saves, const fs::path& Marker,
			const fs::path& Prepared)
		{
			std::error_code Error;
			const bool bHasSettings = fs::exists(Settings, Error);
			if (Error) return FileError("cannot inspect", Settings, Error);
			if (bHasSettings)
			{
				if (auto Failed = CopyProfileFile(Settings, Portable / Settings.filename(), Prepared)) return Failed;
			}
			if (auto Failed = CopyProfileFolder(Saves, Portable / "Saves", Prepared)) return Failed;
			if (auto Failed = CopyProfileFolder(Saves.parent_path() / "States", Portable / "States", Prepared)) return Failed;

			std::ofstream Complete(Prepared, std::ios::binary);
			Complete.close();
			if (!Complete) return MakeError("cannot write the portable profile import marker");
			const auto Published = PublishNewFile(Prepared, Marker);
			return Published ? std::nullopt : std::optional<FError>(Published.Error());
		}
	}

	std::optional<FError> ImportPortableProfile(const fs::path& Portable, const fs::path& Settings, const fs::path& Saves)
	{
		const fs::path Marker = Portable / ".profile-imported";
		std::error_code Error;
		const auto Status = fs::symlink_status(Marker, Error);
		if (Error && Error != std::errc::no_such_file_or_directory) return FileError("cannot inspect", Marker, Error);
		if (fs::is_regular_file(Status)) return std::nullopt;
		if (fs::exists(Status)) return MakeError("the portable profile import marker is unavailable");

		const auto Now = std::chrono::system_clock::now().time_since_epoch().count();
		const fs::path Prepared = Portable / (".profile-import-" + std::to_string(Now) + ".tmp");
		auto Failed = ImportFiles(Portable, Settings, Saves, Marker, Prepared);
		if (Failed) fs::remove(Prepared, Error);
		return Failed;
	}
}
