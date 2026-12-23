#pragma once

#include <memory>
#include <optional>
#include <string>
#include <thread>

namespace SdlKit
{
	/** What a server answered: its HTTP status, 0 where no answer came, and the page. */
	struct FWebPage
	{
		int Status = 0;
		std::string Body{};
	};

	/** A page asked for by what the system has for it, its proxies and certificates with it, on a thread of its own. */
	class FWebRequest
	{
	public:
		/** Asks for the page at Address at once. Agent: what the program names itself to the server. */
		FWebRequest(std::string Address, std::string Agent);
		~FWebRequest();
		FWebRequest(const FWebRequest&) = delete;
		FWebRequest& operator=(const FWebRequest&) = delete;

		/** The answer, once, when it has come. */
		std::optional<FWebPage> Take();

	private:
		struct FState;
		std::shared_ptr<FState> State;
		std::thread Asking;
	};
}
