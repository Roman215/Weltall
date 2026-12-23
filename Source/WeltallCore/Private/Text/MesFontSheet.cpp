#include "Text/MesFontSheet.h"

#include "Foundation/NumberText.h"

#include <algorithm>
#include <optional>

namespace Weltall
{
	namespace
	{
		constexpr uint8 FirstCode = 0x10;
		constexpr FMesCode BoxGlyph{0xFF, 0xFF};
		/** A narrow glyph's pixels stay left of this column: its outline then ends before the next glyph's cell begins. */
		constexpr int32 NarrowColumns = 6;
		constexpr uint16 PastNarrowColumns = 0xFFFF >> NarrowColumns;
		constexpr uint8 Opaque = 255;
		constexpr uint8 HalfOpaque = 128;

		/** The codes of Encoding's sheet, in the cells' order: the glyphs of one byte, those of two, the port's own, then the box. */
		std::vector<FMesCode> CodesOf(const FMesEncoding& Encoding)
		{
			std::vector<FMesCode> Codes;
			for (int32 Code = FirstCode; Code < Encoding.LeadByte; ++Code)
			{
				Codes.push_back({0, static_cast<uint8>(Code)});
			}
			for (int32 Later = 0; Later < Encoding.LaterGlyphs; ++Later)
			{
				Codes.push_back({static_cast<uint8>(Encoding.LeadByte + (Later >> 8)), static_cast<uint8>(Later)});
			}
			for (int32 Added = 0; Added < Encoding.AddedGlyphs; ++Added)
			{
				Codes.push_back({Encoding.FirstAdded.Lead, static_cast<uint8>(Encoding.FirstAdded.Code + Added)});
			}
			Codes.push_back(BoxGlyph);
			return Codes;
		}

		std::string CodeName(FMesCode Code)
		{
			std::string Name;
			if (Code.Lead != 0)
			{
				NumberText::AppendHex(Name, Code.Lead, 2);
			}
			NumberText::AppendHex(Name, Code.Code, 2);
			return Name;
		}

		/** The codes a table may name, for the log: the last glyph of one byte, and the first and last of two. */
		std::string CodeNames(const FMesEncoding& Encoding)
		{
			const int32 Last = Encoding.LaterGlyphs - 1;
			return CodeName({0, FirstCode}) + " to " + CodeName({0, static_cast<uint8>(Encoding.LeadByte - 1)}) + ", " + CodeName({Encoding.LeadByte, 0}) + " to "
				+ CodeName({static_cast<uint8>(Encoding.LeadByte + (Last >> 8)), static_cast<uint8>(Last)}) + ", " + CodeName(BoxGlyph);
		}

		std::optional<FMesCode> CodeOfName(std::string_view Name, const FMesEncoding& Encoding)
		{
			const std::optional<uint32> Value = Name.size() == 2 || Name.size() == 4 ? NumberText::Hex(Name) : std::nullopt;
			if (!Value)
			{
				return std::nullopt;
			}
			if (Name.size() == 2)
			{
				return *Value >= FirstCode && *Value < Encoding.LeadByte ? std::optional<FMesCode>(FMesCode{0, static_cast<uint8>(*Value)}) : std::nullopt;
			}
			const FMesCode Code{static_cast<uint8>(*Value >> 8), static_cast<uint8>(*Value)};
			const int32 Later = static_cast<int32>(*Value) - (Encoding.LeadByte << 8);
			const int32 Added = static_cast<int32>(*Value) - (Encoding.FirstAdded.Lead << 8 | Encoding.FirstAdded.Code);
			const bool bGlyph = (Later >= 0 && Later < Encoding.LaterGlyphs) || (Added >= 0 && Added < Encoding.AddedGlyphs);
			return bGlyph || Code == BoxGlyph ? std::optional<FMesCode>(Code) : std::nullopt;
		}

		bool IsNarrow(FMesCode Code, const FMesEncoding& Encoding)
		{
			return Code.Lead == 0 ? Code.Code < Encoding.FirstWideGlyph : Code.Lead == Encoding.LeadByte && Code.Code < Encoding.SecondNarrow;
		}

		std::optional<int32> CellNumber(std::string_view Digits, const FMesEncoding& Encoding)
		{
			if (Digits.empty() || Digits.size() > 4 || !std::all_of(Digits.begin(), Digits.end(), [](char Digit) { return Digit >= '0' && Digit <= '9'; }))
			{
				return std::nullopt;
			}
			int32 Value = 0;
			for (const char Digit : Digits)
			{
				Value = Value * 10 + (Digit - '0');
			}
			return Value < MesFontSheet::Columns * MesFontSheet::Rows(Encoding) ? std::optional<int32>(Value) : std::nullopt;
		}

		std::vector<std::string_view> Fields(std::string_view Line)
		{
			std::vector<std::string_view> Split;
			for (std::size_t Tab = Line.find('\t'); Tab != std::string_view::npos; Tab = Line.find('\t'))
			{
				Split.push_back(Line.substr(0, Tab));
				Line.remove_prefix(Tab + 1);
			}
			Split.push_back(Line);
			return Split;
		}

		/** A pixel's brightness, 0 to 255. */
		int32 Brightness(std::span<const uint8, 4> Pixel)
		{
			return (299 * Pixel[0] + 587 * Pixel[1] + 114 * Pixel[2]) / 1000;
		}

		/** Whether the picture holds clearly drawn pixels both light and dark: letters with outlines of its own. */
		bool DrawsOutlines(const FRgbaPicture& Picture)
		{
			constexpr int32 Dark = 64;
			constexpr int32 Light = 192;
			bool bDark = false;
			bool bLight = false;
			for (std::size_t Pixel = 0; Pixel + 3 < Picture.Pixels.size() && !(bDark && bLight); Pixel += 4)
			{
				if (Picture.Pixels[Pixel + 3] >= HalfOpaque)
				{
					const int32 Shade = Brightness(std::span<const uint8>(Picture.Pixels).subspan(Pixel).first<4>());
					bDark = bDark || Shade < Dark;
					bLight = bLight || Shade >= Light;
				}
			}
			return bDark && bLight;
		}

		/** How much of each pixel the picture's letters cover: its alpha, or with bOutlines the light part of it. */
		std::vector<uint8> LettersOf(const FRgbaPicture& Picture, bool bOutlines)
		{
			std::vector<uint8> Letters(Picture.Pixels.size() / 4);
			for (std::size_t Pixel = 0; Pixel < Letters.size(); ++Pixel)
			{
				const std::span<const uint8, 4> Rgba = std::span<const uint8>(Picture.Pixels).subspan(Pixel * 4).first<4>();
				Letters[Pixel] = bOutlines ? static_cast<uint8>(Rgba[3] * Brightness(Rgba) / 255) : Rgba[3];
			}
			return Letters;
		}

		/** A cell of a picture Width pixels wide at Scale, a byte a pixel. */
		std::vector<uint8> CellOf(std::span<const uint8> Bytes, int32 Width, int32 Scale, int32 Cell)
		{
			const int32 Left = Cell % MesFontSheet::Columns * MesFontSheet::CellWidth * Scale;
			const int32 Top = Cell / MesFontSheet::Columns * MesFontSheet::CellHeight * Scale;
			std::vector<uint8> Cut;
			Cut.reserve(static_cast<std::size_t>(MesFontSheet::CellWidth * Scale * MesFontSheet::CellHeight * Scale));
			for (int32 Row = 0; Row < MesFontSheet::CellHeight * Scale; ++Row)
			{
				const std::span<const uint8> Line = Bytes.subspan(static_cast<std::size_t>((Top + Row) * Width + Left), static_cast<std::size_t>(MesFontSheet::CellWidth * Scale));
				Cut.insert(Cut.end(), Line.begin(), Line.end());
			}
			return Cut;
		}

		/** A cell's glyph as the picture's Letters draw it at Scale: each pixel set where its square of the picture is at least half covered. */
		FMesFont::FGlyphRows RowsOfCell(std::span<const uint8> Letters, int32 Width, int32 Scale, int32 Cell)
		{
			const int32 Left = Cell % MesFontSheet::Columns * MesFontSheet::CellWidth * Scale;
			const int32 Top = Cell / MesFontSheet::Columns * MesFontSheet::CellHeight * Scale;
			FMesFont::FGlyphRows Rows{};
			for (int32 Y = 0; Y < MesFontSheet::CellHeight; ++Y)
			{
				for (int32 X = 0; X < MesFontSheet::CellWidth; ++X)
				{
					int32 Alpha = 0;
					for (int32 Dy = 0; Dy < Scale; ++Dy)
					{
						for (int32 Dx = 0; Dx < Scale; ++Dx)
						{
							Alpha += Letters[static_cast<std::size_t>((Top + Y * Scale + Dy) * Width + Left + X * Scale + Dx)];
						}
					}
					if (Alpha >= HalfOpaque * Scale * Scale)
					{
						Rows[static_cast<std::size_t>(Y)] = static_cast<uint16>(Rows[static_cast<std::size_t>(Y)] | 0x8000 >> X);
					}
				}
			}
			return Rows;
		}
	}

	int32 MesFontSheet::Rows(const FMesEncoding& Encoding)
	{
		return (Encoding.LeadByte - FirstCode + Encoding.LaterGlyphs + Encoding.AddedGlyphs + 1 + Columns - 1) / Columns;
	}

	std::vector<FMesSheetGlyph> MesFontSheet::Glyphs(const FMesCharacters& Characters)
	{
		std::vector<FMesSheetGlyph> Glyphs;
		for (const FMesCode Code : CodesOf(Characters.Encoding()))
		{
			Glyphs.push_back({Code, static_cast<int32>(Glyphs.size()), std::string(Characters.CharacterOf(Code))});
		}
		return Glyphs;
	}

	FRgbaPicture MesFontSheet::Picture(const FMesFont& Font)
	{
		FRgbaPicture Picture{Columns * CellWidth, Rows(Font.Encoding()) * CellHeight, {}};
		Picture.Pixels.assign(static_cast<std::size_t>(Picture.Width * Picture.Height * 4), 0);
		const std::vector<FMesCode> Codes = CodesOf(Font.Encoding());
		for (int32 Cell = 0; Cell < static_cast<int32>(Codes.size()); ++Cell)
		{
			const std::optional<FMesFont::FGlyphRows> Rows = Font.Rows(Codes[static_cast<std::size_t>(Cell)]);
			for (int32 Y = 0; Rows && Y < CellHeight; ++Y)
			{
				for (int32 X = 0; X < CellWidth; ++X)
				{
					if (((*Rows)[static_cast<std::size_t>(Y)] & 0x8000 >> X) == 0)
					{
						continue;
					}
					const std::size_t Pixel = static_cast<std::size_t>((Cell / Columns * CellHeight + Y) * Picture.Width + Cell % Columns * CellWidth + X);
					std::fill_n(Picture.Pixels.begin() + static_cast<std::ptrdiff_t>(Pixel * 4), 4, Opaque);
				}
			}
		}
		return Picture;
	}

	std::string MesFontSheet::Table(const FMesFont& Font, std::span<const FMesSheetGlyph> Glyphs, const std::unordered_map<uint16, int32>& Uses)
	{
		std::string Text = "code\tcell\twidth\tcharacter\tuses\n";
		for (const FMesSheetGlyph& Glyph : Glyphs)
		{
			const auto Used = Uses.find(static_cast<uint16>(Glyph.Code.Lead << 8 | Glyph.Code.Code));
			Text += CodeName(Glyph.Code) + "\t" + std::to_string(Glyph.Cell) + "\t" + std::to_string(Font.WidthUnits(Glyph.Code) * Font.UnitPixels()) + "\t" + Glyph.Character
				+ "\t" + std::to_string(Used != Uses.end() ? Used->second : 0) + "\n";
		}
		return Text;
	}

	TResult<std::shared_ptr<const FMesFontSheet>> FMesFontSheet::Read(std::string_view Table, const FRgbaPicture* Picture, FReport Report,
		const FMesCharacters& Characters)
	{
		const FMesEncoding& Encoding = Characters.Encoding();
		auto Sheet = std::make_shared<FMesFontSheet>();
		Sheet->Typed = Characters;
		const auto Say = [&Report](const std::string& Problem)
		{
			if (Report)
			{
				Report(Problem);
			}
		};
		std::vector<FMesSheetGlyph> Cells;
		if (Table.empty())
		{
			Cells = MesFontSheet::Glyphs(Characters);
		}
		int32 Number = 0;
		while (!Table.empty())
		{
			const std::size_t Break = Table.find('\n');
			std::string_view Line = Table.substr(0, Break);
			Table.remove_prefix(Break == std::string_view::npos ? Table.size() : Break + 1);
			++Number;
			if (!Line.empty() && Line.back() == '\r')
			{
				Line.remove_suffix(1);
			}
			if (Line.empty() || Line.starts_with("code"))
			{
				continue;
			}
			const std::vector<std::string_view> Words = Fields(Line);
			const std::optional<FMesCode> Code = CodeOfName(Words[0], Encoding);
			const std::optional<int32> Cell = Words.size() > 1 ? CellNumber(Words[1], Encoding) : std::nullopt;
			const std::string Where = "font.tsv line " + std::to_string(Number) + ": ";
			if (!Code || !Cell)
			{
				Say(Where + "a cell is a glyph's code (" + CodeNames(Encoding) + ") and its number in the sheet: the line is left out");
				continue;
			}
			const std::string_view Width = Words.size() > 2 ? Words[2] : std::string_view();
			const uint16 Key = static_cast<uint16>(Code->Lead << 8 | Code->Code);
			if (Width == "8" || Width == "12")
			{
				const int32 Units = Width == "8" ? 2 : 3;
				if (Units != (IsNarrow(*Code, Encoding) ? 2 : 3))
				{
					Sheet->OwnWidths[Key] = Units;
				}
			}
			else if (!Width.empty())
			{
				Say(Where + "a glyph is 8 or 12 pixels wide: " + CodeName(*Code) + " keeps its own width");
			}
			const std::string_view Character = Words.size() > 3 ? Words[3] : std::string_view();
			const bool bOneCharacter = Utf8SequenceLength(Character) == Character.size() && Character != "{" && Character != "}";
			if (!Character.empty() && Character != " " && !bOneCharacter)
			{
				Say(Where + "a glyph stands for one character: " + CodeName(*Code) + " keeps its own");
			}
			else if (!Character.empty() && Character != " ")
			{
				Sheet->Typed.Set(*Code, Character);
			}
			Cells.push_back({*Code, *Cell, std::string(Character)});
		}
		if (Picture == nullptr)
		{
			return std::shared_ptr<const FMesFontSheet>(std::move(Sheet));
		}
		const int32 Width = MesFontSheet::Columns * MesFontSheet::CellWidth;
		const int32 Height = MesFontSheet::Rows(Encoding) * MesFontSheet::CellHeight;
		const int32 Scale = Picture->Width / Width;
		if (Scale < 1 || Scale > MesFontSheet::MostScale || Picture->Width != Scale * Width || Picture->Height != Scale * Height
			|| Picture->Pixels.size() != static_cast<std::size_t>(Picture->Width) * static_cast<std::size_t>(Picture->Height) * 4)
		{
			return MakeError("the font sheet's picture is " + std::to_string(Picture->Width) + " x " + std::to_string(Picture->Height) + " pixels: it is the export's grid of "
				+ std::to_string(Width) + " x " + std::to_string(Height) + ", or that grid 2 to " + std::to_string(MesFontSheet::MostScale) + " times as large");
		}
		Sheet->PictureScale = Scale;
		Sheet->bOutlines = DrawsOutlines(*Picture);
		const std::vector<uint8> Letters = LettersOf(*Picture, Sheet->bOutlines);
		std::shared_ptr<FFineGlyphs> Fine;
		std::vector<uint8> Alphas;
		if (Scale > 1)
		{
			Fine = std::make_shared<FFineGlyphs>(FFineGlyphs::Make(Scale, MesFontSheet::Columns * MesFontSheet::Rows(Encoding)));
			if (Sheet->bOutlines)
			{
				Alphas.resize(Letters.size());
				for (std::size_t Pixel = 0; Pixel < Alphas.size(); ++Pixel)
				{
					Alphas[Pixel] = Picture->Pixels[Pixel * 4 + 3];
				}
			}
		}
		for (const FMesSheetGlyph& Cell : Cells)
		{
			const FMesFont::FGlyphRows Rows = RowsOfCell(Letters, Picture->Width, Scale, Cell.Cell);
			if (Fine != nullptr)
			{
				Fine->Draw(Cell.Cell, CellOf(Letters, Picture->Width, Scale, Cell.Cell), Sheet->bOutlines ? CellOf(Alphas, Picture->Width, Scale, Cell.Cell) : std::vector<uint8>{});
				Sheet->FineCells[static_cast<uint16>(Cell.Code.Lead << 8 | Cell.Code.Code)] = Cell.Cell;
			}
			const auto Own = Sheet->OwnWidths.find(static_cast<uint16>(Cell.Code.Lead << 8 | Cell.Code.Code));
			const bool bNarrow = Own != Sheet->OwnWidths.end() ? Own->second == 2 : IsNarrow(Cell.Code, Encoding);
			if (bNarrow && std::any_of(Rows.begin(), Rows.end(), [](uint16 Row) { return (Row & PastNarrowColumns) != 0; }))
			{
				Say("font.png: glyph " + CodeName(Cell.Code) + " draws past its first " + std::to_string(NarrowColumns)
					+ " columns: the game advances it 8 pixels, and the next glyph cuts its outline's right edge");
			}
			Sheet->Drawn.push_back({Cell.Code, Rows});
		}
		Sheet->Fine = std::move(Fine);
		return std::shared_ptr<const FMesFontSheet>(std::move(Sheet));
	}

	void FMesFontSheet::DrawInto(FMesFont& Font) const
	{
		for (const auto& [Code, Rows] : Drawn)
		{
			Font.SetRows(Code, Rows);
		}
		for (const auto& [Key, Units] : OwnWidths)
		{
			Font.SetWidthUnits({static_cast<uint8>(Key >> 8), static_cast<uint8>(Key)}, Units * 4 / Font.UnitPixels());
		}
		Font.DrawAccentedLetters();
		if (Fine != nullptr && !Font.IsVariableWidth())
		{
			Font.SetFineGlyphs(Fine, FineCells);
		}
	}
}
