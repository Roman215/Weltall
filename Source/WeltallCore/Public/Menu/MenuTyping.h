#pragma once

#include "Foundation/Types.h"

#include <string>

namespace Weltall
{
	/** How the keyboard on a device's screen was closed. */
	enum class ETypingEnd : uint8
	{
		/** It was not: typing goes on, or a keyboard of its own types. */
		None,
		Done,
		Cancelled,
	};

	/** Text the player types into the menus: on the keyboard, or on the one a device puts on its screen. */
	class IMenuTyping
	{
	public:
		virtual ~IMenuTyping() = default;

		/** Typing goes on from Text. bSecret: a password, which the device neither shows nor learns. */
		virtual void Start(const std::string& Text, bool bSecret) = 0;
		virtual void Stop() = 0;
		/** The text as typed so far, in UTF-8. */
		virtual const std::string& Text() const = 0;
		virtual ETypingEnd End() const = 0;
	};
}
