#include "Host/LogReport.h"

namespace Weltall::Sdl
{
	void LogReport(EReport Kind, const std::string& Line)
	{
		SDL_LogPriority Priority = SDL_LOG_PRIORITY_INFO;
		switch (Kind)
		{
		case EReport::Detail:
			Priority = SDL_LOG_PRIORITY_VERBOSE;
			break;
		case EReport::Note:
			break;
		case EReport::Warning:
			Priority = SDL_LOG_PRIORITY_WARN;
			break;
		case EReport::Error:
			Priority = SDL_LOG_PRIORITY_ERROR;
			break;
		}
		SDL_LogMessage(SDL_LOG_CATEGORY_APPLICATION, Priority, "%s", Line.c_str());
	}

	FLogOutput::FLogOutput(const std::filesystem::path& Folder) : Kept(Folder)
	{
		SDL_SetLogOutputFunction(&FLogOutput::Write, this);
	}

	FLogOutput::~FLogOutput()
	{
		SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), nullptr);
	}

	void SDLCALL FLogOutput::Write(void* Output, int Category, SDL_LogPriority Priority, const char* Line)
	{
		const EReport Kind = Priority >= SDL_LOG_PRIORITY_ERROR ? EReport::Error : Priority == SDL_LOG_PRIORITY_WARN ? EReport::Warning : EReport::Note;
		static_cast<FLogOutput*>(Output)->Kept.Write(Kind, Line);
		SDL_GetDefaultLogOutputFunction()(nullptr, Category, Priority, Line);
	}
}
