#include "Kit/WebRequest.h"

#include "Kit/WebFetch.h"

#include <SDL3/SDL_platform_defines.h>

#include <mutex>
#include <utility>

namespace SdlKit
{
	struct FWebRequest::FState
	{
		std::atomic<bool> bStopped = false;
		std::mutex Access;
		std::optional<FWebPage> Page;
	};

	FWebRequest::FWebRequest(std::string Address, std::string Agent) : State(std::make_shared<FState>())
	{
		Asking = std::thread([Kept = State, Address = std::move(Address), Agent = std::move(Agent)]()
		{
			FWebPage Page = FetchWebPage(Address, Agent, Kept->bStopped);
			const std::lock_guard Lock(Kept->Access);
			Kept->Page = std::move(Page);
		});
	}

	FWebRequest::~FWebRequest()
	{
		State->bStopped = true;
#if defined(SDL_PLATFORM_WINDOWS)
		// Windows' own call is not given up early, and a program that ends takes the thread with it.
		Asking.detach();
#else
		Asking.join();
#endif
	}

	std::optional<FWebPage> FWebRequest::Take()
	{
		const std::lock_guard Lock(State->Access);
		return std::exchange(State->Page, std::nullopt);
	}
}
