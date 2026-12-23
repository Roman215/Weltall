#pragma once

#include "Foundation/Report.h"
#include "Host/LogFile.h"

#include <SDL3/SDL_log.h>

#include <filesystem>
#include <string>

namespace Weltall::Sdl
{
	/** A line of the game's into SDL's log. */
	void LogReport(EReport Kind, const std::string& Line);

	/** SDL's log written to a file of the player's while this lives, besides where SDL shows it by itself. */
	class FLogOutput
	{
	public:
		explicit FLogOutput(const std::filesystem::path& Folder);
		~FLogOutput();
		FLogOutput(const FLogOutput&) = delete;
		FLogOutput& operator=(const FLogOutput&) = delete;

		const std::filesystem::path& File() const { return Kept.File(); }

	private:
		static void SDLCALL Write(void* Output, int Category, SDL_LogPriority Priority, const char* Line);

		FLogFile Kept;
	};
}
