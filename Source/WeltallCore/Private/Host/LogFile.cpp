#include "Host/LogFile.h"

#include "Foundation/PathText.h"

#include <chrono>
#include <ctime>
#include <system_error>
#include <vector>

namespace Weltall
{
	namespace
	{
		constexpr const char* LogName = "Weltall.log";
		constexpr const char* KeptPrefix = "Weltall-backup-";
		constexpr std::chrono::hours KeptFor{5 * 24};

		std::string NowText()
		{
			const std::time_t Now = std::time(nullptr);
			std::tm Local{};
#if defined(_WIN32)
			localtime_s(&Local, &Now);
#else
			localtime_r(&Now, &Local);
#endif
			char Text[32] = "";
			std::strftime(Text, sizeof(Text), "%Y.%m.%d-%H.%M.%S", &Local);
			return Text;
		}

		void RemoveOld(const std::filesystem::path& Folder)
		{
			std::error_code Error;
			std::vector<std::filesystem::path> Old;
			const auto Oldest = std::filesystem::file_time_type::clock::now() - KeptFor;
			for (std::filesystem::directory_iterator Entry(Folder, Error), End; !Error && Entry != End; Entry.increment(Error))
			{
				const std::string Name = PathText(Entry->path().filename());
				std::error_code Unread;
				const auto Written = std::filesystem::last_write_time(Entry->path(), Unread);
				if (Name.starts_with(KeptPrefix) && Name.ends_with(".log") && !Unread && Written < Oldest)
				{
					Old.push_back(Entry->path());
				}
			}
			for (const std::filesystem::path& File : Old)
			{
				std::filesystem::remove(File, Error);
			}
		}
	}

	FLogFile::FLogFile(const std::filesystem::path& Folder) : Path(Folder / LogName)
	{
		std::error_code Error;
		std::filesystem::create_directories(Folder, Error);
		RemoveOld(Folder);
		std::filesystem::rename(Path, Folder / (KeptPrefix + NowText() + ".log"), Error);
		Stream.open(Path, std::ios::binary | std::ios::trunc);
	}

	void FLogFile::Write(EReport Kind, const std::string& Line)
	{
		const std::string Text = "[" + NowText() + "] " + (Kind == EReport::Error ? "Error: " : Kind == EReport::Warning ? "Warning: " : "") + Line + "\n";
		const std::lock_guard Lock(Writing);
		Stream << Text << std::flush;
	}
}
