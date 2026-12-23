#pragma once

#include "Kit/WebRequest.h"

#include <atomic>
#include <string>

namespace SdlKit
{
	/** How long a server has to answer, and the longest page taken from it. */
	inline constexpr int AnswerSeconds = 15;
	inline constexpr std::size_t MostPageBytes = 4 * 1024 * 1024;

	/**
	 * The page at Address, waited for on the calling thread; each system has its own (WebFetch*.cpp, WebFetch.mm). Where it
	 * can, it gives up soon after bStopped.
	 */
	FWebPage FetchWebPage(const std::string& Address, const std::string& Agent, const std::atomic<bool>& bStopped);
}
