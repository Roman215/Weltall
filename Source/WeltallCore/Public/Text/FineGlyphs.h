#pragma once

#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Weltall
{
	/**
	 * The message font drawn finer than the game's pixels, as a player's sheet has it (FMesFontSheet): a renderer draws
	 * these where a text image holds the font's own glyphs (FVramGlyphs). Its cells are FMesFont's, 12 x 13 of the game's
	 * pixels with the letter a pixel right and down, each pixel Scale x Scale texels, Columns cells a row.
	 */
	struct FFineGlyphs
	{
		static constexpr int32 Columns = 16;
		/** A texel: how much of it the letter covers, then how much the letter with its outline does. */
		static constexpr int32 TexelBytes = 2;

		int32 Scale = 0;
		int32 Width = 0;
		int32 Height = 0;
		/** Row by row from the top left. */
		std::vector<uint8> Texels;

		/** Room for Cells cells with nothing drawn in them. */
		WELTALLCORE_API static FFineGlyphs Make(int32 Scale, int32 Cells);

		/**
		 * Draws a letter into Cell: FMesFont's 12 x 11 pixels of a glyph at Scale, a byte of coverage a texel. Its outline is
		 * what Ink covers besides (as large, the letter included), or without one the game's own: a pixel of the game's all
		 * round the letter, cut to the cell; round at the corners, where the game's pixels only allow square ones.
		 */
		WELTALLCORE_API void Draw(int32 Cell, std::span<const uint8> Letter, std::span<const uint8> Ink = {});
	};
}
