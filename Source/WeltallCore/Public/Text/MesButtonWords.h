#pragma once

#include "Foundation/Types.h"
#include "Input/PadState.h"
#include "Text/MesWindow.h"

#include <span>
#include <vector>

namespace Weltall
{
	/**
	 * A button the text names in words ("the R1 button", "the L2 and R2 buttons", "the Directional button", Ｒ１ボタン,
	 * 方向キー): the glyphs of its name in the line, where the name ends (the units of the glyph after it), and the button. The
	 * directional buttons are one name: Button is Up and bDirections set.
	 */
	struct FMesButtonWord
	{
		std::size_t FirstGlyph = 0;
		std::size_t GlyphCount = 0;
		int16 EndUnits = 0;
		EPadButton Button = EPadButton::Select;
		bool bDirections = false;
	};

	/**
	 * The buttons a typed line names in words: L1, L2, R1, R2, Start, Select or Directional as a whole word, followed by
	 * "button" or "buttons" (either case), or by "and" and another such name and those. The glyphs may read on past the
	 * line's end into the next line's (a MesLineEnd between them), where the text breaks a name from its word: "the L1 /
	 * button", "the L2 and / R2 buttons". The Japanese text's names are found before ボタン or キー as well. Out keeps its
	 * memory.
	 */
	WELTALLCORE_API void FindMesButtonWords(std::span<const FMesPlacedGlyph> Glyphs, std::vector<FMesButtonWord>& Out,
		const FMesEncoding& Encoding = FMesEncoding::Usa());

	/**
	 * Whether the shape at Index (a face button's glyph) stands for its button there: always in the English text, which
	 * writes it for nothing else. The Japanese text also draws the four as plain signs (a list's marks, a name left
	 * blank, "times five"); a button is followed by ボタン, の or its number, other buttons between them read past.
	 */
	WELTALLCORE_API bool IsMesButtonGlyph(std::span<const FMesPlacedGlyph> Glyphs, std::size_t Index, const FMesEncoding& Encoding);
}
