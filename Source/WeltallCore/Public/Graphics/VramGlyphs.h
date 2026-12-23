#pragma once

#include "Foundation/Types.h"

#include <memory>
#include <vector>

namespace Weltall
{
	struct FFineGlyphs;

	/**
	 * Which part of a finer font's glyph (FFineGlyphs) a unit of a text image shows for one of the two lines it holds: the
	 * glyph's cell, the place of the unit's four pixels across it and their row. 0 for none.
	 */
	namespace GlyphMark
	{
		/** The cells a mark tells apart. */
		inline constexpr int32 MostCells = 511;
		inline constexpr int32 ColumnShift = 9;
		inline constexpr int32 RowShift = 11;
		/** The image holds the letter alone, without its outline, as the value 1. */
		inline constexpr uint16 LetterOnly = 0x8000;

		/** The mark of a unit that lies Column units and Row rows into Cell. */
		constexpr uint16 Of(int32 Cell, int32 Column, int32 Row)
		{
			return static_cast<uint16>((Cell + 1) | Column << ColumnShift | Row << RowShift);
		}
	}

	/** The finer glyphs a text image shows, for a renderer to draw in place of the pixels the image holds of them. */
	struct FVramGlyphs
	{
		std::shared_ptr<const FFineGlyphs> Font;
		/** Per unit of the image, the GlyphMark of its even line (its pixels' low two bits) in the low half and of its odd line in the high; empty when no glyph is marked. */
		std::vector<uint32> Marks;
	};
}
