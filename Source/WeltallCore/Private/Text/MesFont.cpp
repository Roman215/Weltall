#include "Text/MesFont.h"

#include "Foundation/Crc32.h"
#include "Foundation/LittleEndian.h"
#include "Text/MesAccents.h"
#include "Text/MesGlyphs.h"

#include <algorithm>
#include <utility>

namespace Weltall
{
	namespace
	{
		constexpr std::size_t HeaderBytes = 14;
		constexpr int32 GlyphRows = FMesFont::GlyphRows;
		constexpr int32 GlyphColumns = FMesFont::GlyphColumns;
		constexpr uint8 BoxLead = 0xFF;
		constexpr uint8 BoxCode = 0xFF;

		struct FFaceButtonGlyph
		{
			/** The CRC-32 of the glyph's bytes in the USA release's font, which the Japanese one's shapes are too. */
			uint32 PictureCrc = 0;
			EPadButton Button = EPadButton::Cross;
		};
		/** In the order of FMesEncoding's buttons. */
		constexpr std::array<FFaceButtonGlyph, 4> FaceButtonGlyphs{{{0x7B1ABF8Fu, EPadButton::Circle}, {0x0DDA394Bu, EPadButton::Square},
			{0x27FB8567u, EPadButton::Triangle}, {0xC7E4980Bu, EPadButton::Cross}}};
		/** The CRC-32 of the star's glyph (☆, 6Dh) in the USA release's font. */
		constexpr uint32 StarPictureCrc = 0xE7C3C101u;

		/** A glyph pixel: rows are big-endian with the leftmost pixel in bit 15. */
		bool IsSet(std::span<const uint8> Glyph, int32 X, int32 Y)
		{
			if (X < 0 || X >= GlyphColumns || Y < 0 || Y >= GlyphRows)
			{
				return false;
			}
			const uint16 Row = static_cast<uint16>(Glyph[static_cast<std::size_t>(Y) * 2] << 8 | Glyph[static_cast<std::size_t>(Y) * 2 + 1]);
			return (Row >> (15 - X) & 1) != 0;
		}
	}

	TResult<FMesFont> FMesFont::Parse(std::span<const uint8> Font, std::span<const uint8> BoxGlyph)
	{
		if (Font.size() < HeaderBytes || BoxGlyph.size() < GlyphBytes)
		{
			return MakeError("the message font is too short");
		}
		const uint16 GlyphsOffset = LittleEndian::ReadU16(Font, 2);
		if (GlyphsOffset > Font.size())
		{
			return MakeError("the message font's glyphs lie outside it");
		}
		FMesFont Result;
		Result.SecondPageLead = static_cast<uint8>(LittleEndian::ReadU16(Font, 4));
		Result.SecondPageOffset = LittleEndian::ReadU16(Font, 6);
		Result.NarrowCount = LittleEndian::ReadU16(Font, 8);
		Result.SecondPageNarrowCount = LittleEndian::ReadU16(Font, 10);
		Result.FirstCode = LittleEndian::ReadU16(Font, 12);
		Result.Glyphs.assign(Font.begin() + GlyphsOffset, Font.end());
		Result.Header.assign(Font.begin(), Font.begin() + GlyphsOffset);
		std::copy_n(BoxGlyph.begin(), GlyphBytes, Result.Box.begin());
		for (std::size_t Index = 0; Index < FaceButtonGlyphs.size(); ++Index)
		{
			const std::optional<std::span<const uint8>> Glyph = Result.GlyphOf(Result.Encoding().Buttons[Index]);
			if (Glyph && Crc32(*Glyph) == FaceButtonGlyphs[Index].PictureCrc)
			{
				Result.DrawnFaceButtons = static_cast<uint8>(Result.DrawnFaceButtons | 1u << Index);
			}
		}
		// The first page's codes: from the lead byte on, codes take a second byte.
		const uint32 FirstPageEnd = Result.SecondPageLead != 0 ? Result.SecondPageLead : 0x100;
		for (uint32 Code = Result.FirstCode; Code < FirstPageEnd && !Result.StarCode; ++Code)
		{
			const FMesCode Candidate{0, static_cast<uint8>(Code)};
			const std::optional<std::span<const uint8>> Glyph = Result.GlyphOf(Candidate);
			if (Glyph && Crc32(*Glyph) == StarPictureCrc)
			{
				Result.StarCode = Candidate;
			}
		}
		if (Result.Encoding().IsJapanese())
		{
			Result.AddLackingCharacters();
		}
		Result.DrawAccentedLetters();
		return Result;
	}

	const FMesEncoding& FMesFont::Encoding() const
	{
		if (OwnEncoding != nullptr)
		{
			return *OwnEncoding;
		}
		return SecondPageLead == FMesEncoding::Japanese().LeadByte ? FMesEncoding::Japanese() : FMesEncoding::Usa();
	}

	std::optional<FMesCode> FMesFont::CodeOf(char Character) const
	{
		return MesCodeOfCharacter(Character, Encoding());
	}

	std::optional<FMesCode> FMesFont::AccentedCodeOf(std::string_view Character)
	{
		for (std::size_t Index = 0; Index < MesAccents::Letters.size(); ++Index)
		{
			if (MesAccents::Letters[Index].Character == Character)
			{
				return FMesCode{MesAccents::Lead, static_cast<uint8>(MesAccents::FirstCode + Index)};
			}
		}
		return std::nullopt;
	}

	void FMesFont::DrawAccentedLetters()
	{
		Accented.assign(MesAccents::Letters.size() * GlyphBytes, 0);
		for (std::size_t Index = 0; Index < MesAccents::Letters.size(); ++Index)
		{
			const MesAccents::FAccented& Letter = MesAccents::Letters[Index];
			const FMesCode Plain = *CodeOf(Letter.Letter);
			const FMesCode Code{MesAccents::Lead, static_cast<uint8>(MesAccents::FirstCode + Index)};
			SetRows(Code, MesAccents::Compose(Rows(Plain).value_or(FGlyphRows{}), Letter));
			SetWidthUnits(Code, WidthUnits(Plain));
		}
	}

	void FMesFont::AddLackingCharacters()
	{
		constexpr int32 LetterColumns = 6;
		const auto RowsOf = [this](char Character) { return Rows(*CodeOf(Character)).value_or(FGlyphRows{}); };
		const auto Add = [this](char Character, const FGlyphRows& Drawn) {
			const FMesCode Code = *CodeOf(Character);
			const std::size_t End = SecondPageOffset + static_cast<std::size_t>(Code.Lead - SecondPageLead) * 0x1600 + (Code.Code + std::size_t{1}) * GlyphBytes;
			Glyphs.resize(std::max(Glyphs.size(), End));
			SetRows(Code, Drawn);
			SetWidthUnits(Code, 2);
		};
		// Q: the O with a stroke through its lower right corner.
		FGlyphRows Letter = RowsOf('O');
		std::size_t Foot = Letter.size() - 1;
		while (Foot > 0 && Letter[Foot] == 0)
		{
			--Foot;
		}
		int32 Right = 0;
		for (const uint16 Row : Letter)
		{
			for (int32 Column = Right; Column < LetterColumns + 1; ++Column)
			{
				Right = (Row & 0x8000 >> Column) != 0 ? Column : Right;
			}
		}
		for (int32 Step = 0; Step < 3 && Foot >= 2; ++Step)
		{
			uint16& Row = Letter[Foot - 2 + static_cast<std::size_t>(Step)];
			Row = static_cast<uint16>(Row | 0x8000 >> std::max(Right - 2 + Step, 0));
		}
		Add('Q', Letter);
		// q: the p turned over, its columns the other way round between its first and its last.
		const FGlyphRows Turned = RowsOf('p');
		uint16 Inked = 0;
		for (const uint16 Row : Turned)
		{
			Inked = static_cast<uint16>(Inked | Row);
		}
		int32 First = 0;
		int32 Last = GlyphColumns - 1;
		while (First < Last && (Inked & 0x8000 >> First) == 0)
		{
			++First;
		}
		while (Last > First && (Inked & 0x8000 >> Last) == 0)
		{
			--Last;
		}
		Letter = {};
		for (std::size_t Row = 0; Row < Turned.size(); ++Row)
		{
			for (int32 Column = First; Column <= Last; ++Column)
			{
				if ((Turned[Row] & 0x8000 >> Column) != 0)
				{
					Letter[Row] = static_cast<uint16>(Letter[Row] | 0x8000 >> (First + Last - Column));
				}
			}
		}
		Add('q', Letter);
		// The apostrophe: the quotation mark's first stroke, a column further in.
		Letter = RowsOf('"');
		for (uint16& Row : Letter)
		{
			const auto Bit = [Row](int32 Column) { return (Row & 0x8000 >> Column) != 0; };
			int32 Column = 0;
			while (Column < LetterColumns / 2 && !Bit(Column))
			{
				++Column;
			}
			uint16 Stroke = 0;
			while (Column < LetterColumns / 2 && Bit(Column))
			{
				Stroke = static_cast<uint16>(Stroke | 0x8000 >> (Column + 1));
				++Column;
			}
			Row = Stroke;
		}
		Add('\'', Letter);
	}

	std::optional<EPadButton> FMesFont::FaceButton(FMesCode Code) const
	{
		for (std::size_t Index = 0; Index < FaceButtonGlyphs.size(); ++Index)
		{
			if (Code == Encoding().Buttons[Index] && (DrawnFaceButtons >> Index & 1) != 0)
			{
				return FaceButtonGlyphs[Index].Button;
			}
		}
		return std::nullopt;
	}

	void FMesFont::SetWidthUnits(FMesCode Code, int32 Units)
	{
		OwnWidths[static_cast<uint16>(Code.Lead << 8 | Code.Code)] = Units;
	}

	void FMesFont::SetVariableWidths(const std::array<uint8, 256>& Pixels)
	{
		SetVariableWidths(Pixels, Pixels);
	}

	void FMesFont::SetVariableWidths(const std::array<uint8, 256>& Pixels, const std::array<uint8, 256>& DrawnPixels)
	{
		VariableWidths = Pixels;
		VariableDrawWidths = DrawnPixels;
		bVariableWidth = true;
		// The accented letters' widths follow their plain ones', in pixels from here.
		DrawAccentedLetters();
	}

	int32 FMesFont::VariableDrawWidth(FMesCode Code) const
	{
		return MesAccents::IsLetter(Code) ? WidthUnits(Code) : VariableDrawWidths[Code.Code];
	}

	int32 FMesFont::WidthUnits(FMesCode Code) const
	{
		if (!OwnWidths.empty())
		{
			if (const auto Own = OwnWidths.find(static_cast<uint16>(Code.Lead << 8 | Code.Code)); Own != OwnWidths.end())
			{
				return Own->second;
			}
		}
		if (bVariableWidth)
		{
			return VariableWidths[Code.Code];
		}
		// As the kernel compares them: a one-byte code before the first glyph counts as narrow too.
		bool bNarrow = false;
		if (Code.Lead == 0)
		{
			bNarrow = static_cast<int32>(Code.Code) - static_cast<int32>(FirstCode) < static_cast<int32>(NarrowCount)
				|| (OwnEncoding != nullptr && OwnEncoding->IsNarrow(Code));
		}
		else if (Code.Lead == SecondPageLead)
		{
			bNarrow = Code.Code < SecondPageNarrowCount;
		}
		return bNarrow ? 2 : 3;
	}

	std::optional<std::span<const uint8>> FMesFont::GlyphOf(FMesCode Code) const
	{
		if (Code.Lead == BoxLead && Code.Code == BoxCode)
		{
			return std::span<const uint8>(Box);
		}
		if (MesAccents::IsLetter(Code))
		{
			const std::size_t Start = static_cast<std::size_t>(Code.Code - MesAccents::FirstCode) * GlyphBytes;
			return Start < Accented.size() ? std::optional(std::span<const uint8>(Accented).subspan(Start, GlyphBytes)) : std::nullopt;
		}
		// Codes before the first glyph, or past the font, have no glyph (the kernel would draw
		// whatever memory lies there; no text uses them).
		if (Code.Lead == 0 ? Code.Code < FirstCode : Code.Lead < SecondPageLead)
		{
			return std::nullopt;
		}
		const std::size_t Offset = Code.Lead == 0
			? (Code.Code - FirstCode) * GlyphBytes
			: SecondPageOffset + static_cast<std::size_t>(Code.Lead - SecondPageLead) * 0x1600 + Code.Code * GlyphBytes;
		if (Offset + GlyphBytes > Glyphs.size())
		{
			return std::nullopt;
		}
		return std::span<const uint8>(Glyphs).subspan(Offset, GlyphBytes);
	}

	std::optional<FMesFont::FGlyphRows> FMesFont::Rows(FMesCode Code) const
	{
		const std::optional<std::span<const uint8>> Glyph = GlyphOf(Code);
		if (!Glyph)
		{
			return std::nullopt;
		}
		FGlyphRows Rows{};
		for (std::size_t Row = 0; Row < Rows.size(); ++Row)
		{
			Rows[Row] = static_cast<uint16>((*Glyph)[Row * 2] << 8 | (*Glyph)[Row * 2 + 1]);
		}
		return Rows;
	}

	FMesFont::FGlyphRows FMesFont::VariableWidthRows(FMesCode Code) const
	{
		const bool bAccented = MesAccents::IsLetter(Code);
		if (bAccented || Code.Code >= FirstCode)
		{
			return Rows(bAccented ? Code : FMesCode{0, Code.Code}).value_or(FGlyphRows{});
		}
		// Counted from the file's start: the glyph's first byte lies this far before the glyphs.
		const std::ptrdiff_t Start = static_cast<std::ptrdiff_t>(Header.size()) - static_cast<std::ptrdiff_t>((FirstCode - Code.Code) * GlyphBytes);
		const auto Byte = [&](std::ptrdiff_t At) -> uint32 {
			At += Start;
			if (At < 0)
			{
				return 0;
			}
			if (At < static_cast<std::ptrdiff_t>(Header.size()))
			{
				return Header[static_cast<std::size_t>(At)];
			}
			At -= static_cast<std::ptrdiff_t>(Header.size());
			return At < static_cast<std::ptrdiff_t>(Glyphs.size()) ? Glyphs[static_cast<std::size_t>(At)] : 0;
		};
		FGlyphRows Result{};
		for (std::size_t Row = 0; Row < Result.size(); ++Row)
		{
			const std::ptrdiff_t At = static_cast<std::ptrdiff_t>(Row * 2);
			Result[Row] = static_cast<uint16>(Byte(At) << 8 | Byte(At + 1));
		}
		return Result;
	}

	bool FMesFont::SetRows(FMesCode Code, const FGlyphRows& Rows)
	{
		const std::optional<std::span<const uint8>> Glyph = GlyphOf(Code);
		if (!Glyph)
		{
			return false;
		}
		const bool bBox = Glyph->data() == Box.data();
		const bool bAccented = !bBox && MesAccents::IsLetter(Code);
		std::vector<uint8>& Held = bAccented ? Accented : Glyphs;
		uint8* const Bytes = bBox ? Box.data() : Held.data() + (Glyph->data() - Held.data());
		for (std::size_t Row = 0; Row < Rows.size(); ++Row)
		{
			Bytes[Row * 2] = static_cast<uint8>(Rows[Row] >> 8);
			Bytes[Row * 2 + 1] = static_cast<uint8>(Rows[Row] & 0xF0);
		}
		return true;
	}

	void FMesFont::SetFineGlyphs(std::shared_ptr<const FFineGlyphs> Sheet, std::unordered_map<uint16, int32> Cells)
	{
		Fine = std::move(Sheet);
		FineCells = std::move(Cells);
	}

	int32 FMesFont::FineCell(FMesCode Code) const
	{
		const auto Found = FineCells.find(static_cast<uint16>(Code.Lead << 8 | Code.Code));
		return Found != FineCells.end() ? Found->second : -1;
	}

	FMesFont::FCell FMesFont::Cell(FMesCode Code) const
	{
		const std::optional<std::span<const uint8>> Found = GlyphOf(Code);
		if (!Found)
		{
			return {};
		}
		const std::span<const uint8> Glyph = *Found;
		FCell Result{};
		for (int32 Y = 0; Y < CellHeight; ++Y)
		{
			for (int32 X = 0; X < CellWidth; ++X)
			{
				const int32 GlyphX = X - 1;
				const int32 GlyphY = Y - 1;
				bool bOutline = false;
				for (int32 Dy = -1; Dy <= 1 && !bOutline; ++Dy)
				{
					for (int32 Dx = -1; Dx <= 1; ++Dx)
					{
						if ((Dx != 0 || Dy != 0) && IsSet(Glyph, GlyphX + Dx, GlyphY + Dy))
						{
							bOutline = true;
							break;
						}
					}
				}
				Result[static_cast<std::size_t>(Y * CellWidth + X)] = static_cast<uint8>((IsSet(Glyph, GlyphX, GlyphY) ? 1 : 0) | (bOutline ? 2 : 0));
			}
		}
		return Result;
	}
}
