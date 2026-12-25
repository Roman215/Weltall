#include "Foundation/FolderMoves.h"

#include "Foundation/PathText.h"

#include <string>
#include <system_error>
#include <vector>

namespace Weltall
{
	namespace
	{
		namespace fs = std::filesystem;

		bool IsRelativeLink(const fs::path& Path)
		{
			std::error_code Error;
			return fs::is_symlink(fs::symlink_status(Path, Error)) && fs::read_symlink(Path, Error).is_relative();
		}

		std::optional<fs::path> FindRelativeLink(const fs::path& Folder)
		{
			if (IsRelativeLink(Folder))
			{
				return Folder;
			}
			std::error_code Error;
			for (fs::recursive_directory_iterator Entry(Folder, Error); !Error && Entry != fs::recursive_directory_iterator(); Entry.increment(Error))
			{
				if (IsRelativeLink(Entry->path()))
				{
					return Entry->path();
				}
			}
			return std::nullopt;
		}

		/** Moves From to To, or what is in it where both are folders; Moved takes each rename. */
		std::error_code Move(const fs::path& From, const fs::path& To, std::vector<FFolderMove>& Moved)
		{
			std::error_code Error;
			if (!fs::exists(fs::symlink_status(To, Error)))
			{
				fs::rename(From, To, Error);
				if (!Error)
				{
					Moved.push_back({From, To});
				}
				return Error;
			}
			if (!fs::is_directory(From, Error) || !fs::is_directory(To, Error))
			{
				return {};
			}
			// Listed before any of them moves.
			std::vector<fs::path> Names;
			for (fs::directory_iterator Entry(From, Error); !Error && Entry != fs::directory_iterator(); Entry.increment(Error))
			{
				Names.push_back(Entry->path().filename());
			}
			for (std::size_t Index = 0; !Error && Index < Names.size(); ++Index)
			{
				Error = Move(From / Names[Index], To / Names[Index], Moved);
			}
			if (!Error)
			{
				// Gone once empty.
				std::error_code Kept;
				fs::remove(From, Kept);
			}
			return Error;
		}

		void PutBack(const std::vector<FFolderMove>& Moved)
		{
			std::error_code Error;
			for (auto Done = Moved.rbegin(); Done != Moved.rend(); ++Done)
			{
				fs::create_directories(Done->From.parent_path(), Error);
				fs::rename(Done->To, Done->From, Error);
			}
		}
	}

	std::optional<FError> MoveFolders(std::span<const FFolderMove> Moves)
	{
		std::vector<FFolderMove> Moved;
		for (const FFolderMove& Wanted : Moves)
		{
			std::error_code Error;
			if (!fs::is_directory(Wanted.From, Error))
			{
				continue;
			}
			std::string Problem;
			if (const std::optional<fs::path> Link = FindRelativeLink(Wanted.From))
			{
				Problem = PathText(*Link) + " is a relative link";
			}
			else
			{
				fs::create_directories(Wanted.To.parent_path(), Error);
				if (!Error)
				{
					Error = Move(Wanted.From, Wanted.To, Moved);
				}
				if (Error)
				{
					Problem = Error.message();
				}
			}
			if (!Problem.empty())
			{
				PutBack(Moved);
				for (const FFolderMove& Made : Moves)
				{
					// Gone only when empty, and never a file.
					if (fs::is_directory(Made.To.parent_path(), Error))
					{
						fs::remove(Made.To.parent_path(), Error);
					}
				}
				return MakeError("cannot move " + PathText(Wanted.From) + " to " + PathText(Wanted.To) + ": " + Problem);
			}
		}
		return std::nullopt;
	}
}
