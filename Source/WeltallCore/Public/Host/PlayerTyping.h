#pragma once

#include "Menu/MenuTyping.h"

#include <string_view>

namespace Weltall
{
	/**
	 * The text the player types as the host's keyboard gives it: letters, the backspace key and what is pasted, while the
	 * menu asks for them; or, from a device's keyboard on the screen, the whole text at each change and how it was closed.
	 */
	class FPlayerTyping final : public IMenuTyping
	{
	public:
		/** The most bytes a text holds; what is typed past it is dropped. */
		static constexpr std::size_t MostBytes = 256;

		/** Whether the menu asks for text: the host then sends it here. */
		bool IsAsked() const { return bAsked; }
		bool IsSecret() const { return bSecretText; }
		/** Counts the texts asked for: a keyboard on the screen is opened anew for each. */
		uint32 Asked() const { return Count; }

		/** Letters typed or pasted, in UTF-8: added at the end but for what is no letter (a line's end, a tab). */
		WELTALLCORE_API void Add(std::string_view Letters);
		/** The last letter goes. */
		WELTALLCORE_API void Erase();
		/** The text as a keyboard on the screen has it. */
		WELTALLCORE_API void Replace(std::string_view Letters);
		/** The keyboard on the screen was closed. */
		void Close(ETypingEnd How) { Closed = bAsked ? How : ETypingEnd::None; }

		// IMenuTyping
		WELTALLCORE_API void Start(const std::string& Text, bool bSecret) override;
		WELTALLCORE_API void Stop() override;
		const std::string& Text() const override { return Typed; }
		ETypingEnd End() const override { return Closed; }

	private:
		std::string Typed;
		uint32 Count = 0;
		bool bAsked = false;
		bool bSecretText = false;
		ETypingEnd Closed = ETypingEnd::None;
	};
}
