#pragma once

#include "Foundation/Types.h"

namespace Weltall
{
	/** What the Status screen shows a character's weight in: the game keeps kilograms and the USA release shows pounds. */
	enum class EWeightUnit : uint8
	{
		Pounds,
		Kilograms,
	};
}
