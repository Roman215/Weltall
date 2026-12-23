#pragma once

#include "Foundation/Types.h"

#include <functional>
#include <string>

namespace Weltall
{
	/** How much a line of the game's log matters. */
	enum class EReport : uint8
	{
		/** Of use only to someone looking for it: a frontend's log leaves it out unless asked. */
		Detail,
		Note,
		Warning,
		Error,
	};

	/** Takes a line for the log the frontend keeps. */
	using FReportLine = std::function<void(EReport Kind, const std::string& Line)>;
}
