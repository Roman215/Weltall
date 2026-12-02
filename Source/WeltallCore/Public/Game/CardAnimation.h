#pragma once

#include "Foundation/Types.h"

namespace Weltall
{
	/** How File's save and load show the memory card: not at all, in the console's time, or over a chosen time. */
	enum class ECardAnimation : uint8
	{
		Off,
		Original,
		OneSecond,
		TwoSeconds,
		ThreeSeconds,
	};
}
