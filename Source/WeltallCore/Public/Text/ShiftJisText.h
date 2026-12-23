#pragma once

#include "Foundation/Types.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/**
	 * Text of two-byte Shift-JIS characters, as a save's title and the chapters' titles are kept, in UTF-8: letters, digits,
	 * the space and the marks PlainOfFullWidth knows plain when every character is one of those, else each character the
	 * Japanese release's font has a glyph for, the titles' few kanji it lacks (a console draws them from its own font) in
	 * kana. It ends at Text's first one-byte character; a character it cannot give is a space, and the spaces at its end
	 * are cut.
	 */
	WELTALLCORE_API std::string TextOfShiftJis(std::span<const uint8> Text);

	/** Text (UTF-8) in two-byte Shift-JIS characters; none when one of its characters has none here. */
	WELTALLCORE_API std::optional<std::vector<uint8>> ShiftJisOfText(std::string_view Text);
}
