#include "App/SystemWebPages.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_misc.h>

#include <utility>

namespace Weltall::Sdl
{
	bool FSystemWebPages::Ask(const std::string& Address)
	{
		if (Request)
		{
			return false;
		}
		Request = std::make_unique<SdlKit::FWebRequest>(Address, "Weltall/" WELTALL_VERSION);
		return true;
	}

	std::optional<FWebAnswer> FSystemWebPages::TakeAnswer()
	{
		std::optional<SdlKit::FWebPage> Page = Request ? Request->Take() : std::nullopt;
		if (!Page)
		{
			return std::nullopt;
		}
		Request.reset();
		return FWebAnswer{Page->Status, std::move(Page->Body)};
	}

	bool FSystemWebPages::Open(const std::string& Address)
	{
		if (!SDL_OpenURL(Address.c_str()))
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No browser opened %s: %s", Address.c_str(), SDL_GetError());
			return false;
		}
		return true;
	}
}
