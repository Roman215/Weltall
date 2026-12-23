#include "Text/FineGlyphs.h"

#include "Text/MesFont.h"

#include <algorithm>
#include <cmath>

namespace Weltall
{
	namespace
	{
		constexpr float Full = 255.0f;
		/** Coverage below this is a smoothed edge's last trace, which throws no outline. */
		constexpr uint8 Faint = 8;
	}

	FFineGlyphs FFineGlyphs::Make(int32 Scale, int32 Cells)
	{
		FFineGlyphs Glyphs;
		Glyphs.Scale = Scale;
		Glyphs.Width = Columns * FMesFont::CellWidth * Scale;
		Glyphs.Height = (Cells + Columns - 1) / Columns * FMesFont::CellHeight * Scale;
		Glyphs.Texels.assign(static_cast<std::size_t>(Glyphs.Width) * static_cast<std::size_t>(Glyphs.Height) * TexelBytes, 0);
		return Glyphs;
	}

	void FFineGlyphs::Draw(int32 Cell, std::span<const uint8> Letter, std::span<const uint8> Ink)
	{
		const int32 LetterWidth = FMesFont::GlyphColumns * Scale;
		const int32 LetterHeight = FMesFont::GlyphRows * Scale;
		const int32 CellWidth = FMesFont::CellWidth * Scale;
		const int32 CellHeight = FMesFont::CellHeight * Scale;
		const int32 Left = Cell % Columns * CellWidth;
		const int32 Top = Cell / Columns * CellHeight;
		/** The cell's texel at X, Y, counted from where the letter starts: a pixel right and down of the cell's corner. */
		const auto TexelOf = [&](int32 X, int32 Y) -> uint8* {
			X += Scale;
			Y += Scale;
			return X >= 0 && X < CellWidth && Y >= 0 && Y < CellHeight
				? Texels.data() + (static_cast<std::size_t>(Top + Y) * static_cast<std::size_t>(Width) + static_cast<std::size_t>(Left + X)) * TexelBytes
				: nullptr;
		};
		const auto LetterAt = [&](int32 X, int32 Y) -> uint8 {
			return X >= 0 && X < LetterWidth && Y >= 0 && Y < LetterHeight ? Letter[static_cast<std::size_t>(Y * LetterWidth + X)] : uint8{0};
		};

		// How far around a texel of the letter the outline reaches: to a pixel of the game's past the texel's edge.
		const int32 Reach = Scale + 1;
		const int32 Across = 2 * Reach + 1;
		std::vector<float> Distances;
		if (Ink.empty())
		{
			Distances.resize(static_cast<std::size_t>(Across * Across));
			for (int32 Y = -Reach; Y <= Reach; ++Y)
			{
				for (int32 X = -Reach; X <= Reach; ++X)
				{
					Distances[static_cast<std::size_t>((Y + Reach) * Across + X + Reach)] = std::sqrt(static_cast<float>(X * X + Y * Y));
				}
			}
		}
		for (int32 Y = 0; Y < LetterHeight; ++Y)
		{
			for (int32 X = 0; X < LetterWidth; ++X)
			{
				const uint8 Covered = LetterAt(X, Y);
				if (uint8* const Texel = TexelOf(X, Y))
				{
					Texel[0] = Covered;
					Texel[1] = std::max({Texel[1], Covered, Ink.empty() ? uint8{0} : Ink[static_cast<std::size_t>(Y * LetterWidth + X)]});
				}
				// The outline follows the letter's edge: a texel inside it adds nothing its neighbours do not.
				const bool bInside = LetterAt(X - 1, Y) == 255 && LetterAt(X + 1, Y) == 255 && LetterAt(X, Y - 1) == 255 && LetterAt(X, Y + 1) == 255;
				if (!Ink.empty() || Covered < Faint || bInside)
				{
					continue;
				}
				const float Edge = static_cast<float>(Scale) + static_cast<float>(Covered) / Full;
				for (int32 Dy = -Reach; Dy <= Reach; ++Dy)
				{
					for (int32 Dx = -Reach; Dx <= Reach; ++Dx)
					{
						const float Drawn = std::clamp(Edge - Distances[static_cast<std::size_t>((Dy + Reach) * Across + Dx + Reach)], 0.0f, 1.0f);
						uint8* const Texel = Drawn > 0.0f ? TexelOf(X + Dx, Y + Dy) : nullptr;
						if (Texel != nullptr)
						{
							Texel[1] = std::max(Texel[1], static_cast<uint8>(Drawn * Full + 0.5f));
						}
					}
				}
			}
		}
	}
}
