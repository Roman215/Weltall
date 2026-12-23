#pragma once

#include "Foundation/Types.h"

#include <optional>
#include <string>

namespace Weltall
{
	/** What a server answered. */
	struct FWebAnswer
	{
		/** The HTTP status; 0 where no answer came. */
		int32 Status = 0;
		std::string Body{};
	};

	/** The web as the computer reaches it: one page asked for at a time, and the player's browser. */
	class IWebPages
	{
	public:
		virtual ~IWebPages() = default;
		/** Asks for the page at Address (https) without waiting for it; false when it cannot, or while an answer is still to come. */
		virtual bool Ask(const std::string& Address) = 0;
		/** The answer, once, when it has come: with no status where the server was not reached in time. */
		virtual std::optional<FWebAnswer> TakeAnswer() = 0;
		/** Opens Address in the player's browser; false when it cannot. */
		virtual bool Open(const std::string& Address) = 0;
	};
}
