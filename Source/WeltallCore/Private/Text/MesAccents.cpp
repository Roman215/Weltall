#include "Text/MesAccents.h"

#include <algorithm>

namespace Weltall::MesAccents
{
	namespace
	{
		constexpr int32 Rows = FMesFont::GlyphRows;
		/** The first row of the small letters' bodies, and of the capitals'. */
		constexpr int32 SmallTop = 3;
		constexpr int32 CapitalTop = 1;
		/** The rows a capital gives up: its mark then stands on the two above it, a row between them. */
		constexpr int32 GivenUp = SmallTop - CapitalTop;

		/** A mark's rows over a letter five columns wide, its leftmost column in bit 15. */
		constexpr uint16 Row(std::string_view Pixels)
		{
			uint16 Bits = 0;
			for (std::size_t Column = 0; Column < Pixels.size(); ++Column)
			{
				Bits = static_cast<uint16>(Bits | (Pixels[Column] == '#' ? 0x8000 >> Column : 0));
			}
			return Bits;
		}

		constexpr std::array<uint16, 2> MarkRows(EMark Mark)
		{
			switch (Mark)
			{
			case EMark::Acute:
				return {Row("...#."), Row("..#..")};
			case EMark::Grave:
				return {Row(".#..."), Row("..#..")};
			case EMark::Circumflex:
				return {Row("..#.."), Row(".#.#.")};
			case EMark::Diaeresis:
				return {0, Row(".#.#.")};
			case EMark::Tilde:
				return {Row(".#..#"), Row("#.##.")};
			default:
				return {};
			}
		}

		/** The ß, as high as a capital. */
		constexpr FMesFont::FGlyphRows SharpS{0, Row(".##.."), Row("#..#."), Row("#..#."), Row("#.#.."), Row("#..#."), Row("#...#"), Row("#...#"), Row("#.#.#"), Row("#..#."), 0};

		void RemoveRow(FMesFont::FGlyphRows& Glyph, int32 Removed)
		{
			for (int32 At = Removed; At > 0; --At)
			{
				Glyph[static_cast<std::size_t>(At)] = Glyph[static_cast<std::size_t>(At) - 1];
			}
			Glyph[0] = 0;
		}

		/** The capital two rows shorter, its foot in its place: a row like the one above it is taken from its upper half, then from its lower. */
		void Shorten(FMesFont::FGlyphRows& Glyph)
		{
			const auto Repeats = [&Glyph](int32 At) { return Glyph[static_cast<std::size_t>(At)] == Glyph[static_cast<std::size_t>(At) - 1]; };
			int32 Upper = CapitalTop + 1;
			while (Upper < Rows - 1 && !Repeats(Upper))
			{
				++Upper;
			}
			RemoveRow(Glyph, Upper);
			int32 Lower = Rows - 2;
			while (Lower > CapitalTop + GivenUp && !Repeats(Lower))
			{
				--Lower;
			}
			RemoveRow(Glyph, Lower);
		}

		/** The glyph turned half round, its inked columns and its rows' count kept, a row lower than it stood. */
		FMesFont::FGlyphRows Turn(const FMesFont::FGlyphRows& Glyph)
		{
			uint16 Inked = 0;
			int32 Top = Rows;
			int32 Bottom = 0;
			for (int32 At = 0; At < Rows; ++At)
			{
				if (const uint16 Pixels = Glyph[static_cast<std::size_t>(At)]; Pixels != 0)
				{
					Inked = static_cast<uint16>(Inked | Pixels);
					Top = std::min(Top, At);
					Bottom = At;
				}
			}
			FMesFont::FGlyphRows Turned{};
			if (Inked == 0)
			{
				return Turned;
			}
			int32 First = 0;
			int32 Last = FMesFont::GlyphColumns - 1;
			while ((Inked & 0x8000 >> First) == 0)
			{
				++First;
			}
			while ((Inked & 0x8000 >> Last) == 0)
			{
				--Last;
			}
			const int32 Lowered = Bottom < Rows - 1 ? 1 : 0;
			for (int32 At = Top; At <= Bottom; ++At)
			{
				uint16& Pixels = Turned[static_cast<std::size_t>(Top + Bottom - At + Lowered)];
				for (int32 Column = First; Column <= Last; ++Column)
				{
					if ((Glyph[static_cast<std::size_t>(At)] & 0x8000 >> Column) != 0)
					{
						Pixels = static_cast<uint16>(Pixels | 0x8000 >> (First + Last - Column));
					}
				}
			}
			return Turned;
		}
	}

	FMesFont::FGlyphRows Compose(const FMesFont::FGlyphRows& Plain, const FAccented& Letter)
	{
		FMesFont::FGlyphRows Glyph = Plain;
		if (Letter.Mark == EMark::Turned)
		{
			return Turn(Plain);
		}
		if (Letter.Mark == EMark::Drawn)
		{
			return SharpS;
		}
		if (Letter.Mark == EMark::Cedilla)
		{
			Glyph.back() = Row(".##..");
			return Glyph;
		}
		if (Letter.Letter >= 'A' && Letter.Letter <= 'Z')
		{
			Shorten(Glyph);
		}
		// The small letters' free rows, and the i's dot, which its mark replaces.
		for (int32 At = 0; At < SmallTop; ++At)
		{
			Glyph[static_cast<std::size_t>(At)] = 0;
		}
		const std::array<uint16, 2> Mark = MarkRows(Letter.Mark);
		// The i starts a row lower than the other letters, and its mark with it.
		const std::size_t Top = Letter.Letter == 'i' ? 1 : 0;
		Glyph[Top] = Mark[0];
		Glyph[Top + 1] = Mark[1];
		return Glyph;
	}
}
