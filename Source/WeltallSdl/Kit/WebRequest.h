#pragma once

#include <memory>
#include <optional>
#include <string>
#include <thread>

namespace SdlKit
{
	/** What a server is asked. Agent: what the program names itself. Form: the fields of a form to send, as a browser writes them; none, and the page alone is asked for. */
	struct FWebQuery
	{
		std::string Address;
		std::string Agent;
		std::string Form{};
	};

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
		/** Asks at once. */
		explicit FWebRequest(FWebQuery Query);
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
