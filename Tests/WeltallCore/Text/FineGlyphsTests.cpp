#include "Graphics/Vram.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"
#include "Text/FineGlyphs.h"
#include "Text/MesFontSheet.h"
#include "Text/MesRender.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <vector>

using namespace Weltall;

// A font finer than the game's pixels: how a sheet's letters get their outlines, and where text images and VRAM mark them.
namespace
{
	constexpr int32 LetterWidth = FMesFont::GlyphColumns;
	constexpr int32 LetterHeight = FMesFont::GlyphRows;

	/** A letter at Scale, a byte a texel, covered where Draws says. */
	template <typename TDraws>
	std::vector<uint8> Letter(int32 Scale, TDraws&& Draws)
	{
		std::vector<uint8> Covered;
		for (int32 Y = 0; Y < LetterHeight * Scale; ++Y)
		{
			for (int32 X = 0; X < LetterWidth * Scale; ++X)
			{
				Covered.push_back(Draws(X, Y) ? 255 : 0);
			}
		}
		return Covered;
	}

	/** A texel of a cell's: the letter's coverage, and with its outline. */
	std::array<int32, 2> TexelOf(const FFineGlyphs& Glyphs, int32 Cell, int32 X, int32 Y)
	{
		const int32 Left = Cell % FFineGlyphs::Columns * FMesFont::CellWidth * Glyphs.Scale;
		const int32 Top = Cell / FFineGlyphs::Columns * FMesFont::CellHeight * Glyphs.Scale;
		const std::size_t At = (static_cast<std::size_t>(Top + Y) * static_cast<std::size_t>(Glyphs.Width) + static_cast<std::size_t>(Left + X)) * 2;
		return {Glyphs.Texels[At], Glyphs.Texels[At + 1]};
	}

	/** A font of three blank glyphs, 10h and 11h narrow and 12h wide, held finer in cells 4, 5 and 6. */
	FMesFont FineFont()
	{
		std::vector<uint8> File = {0x3A, 0x01, 0x0E, 0x00, 0xFE, 0x00, 0x42, 0x00, 0x02, 0x00, 0x00, 0x00, 0x10, 0x00};
		File.resize(File.size() + 3 * FMesFont::GlyphBytes, 0);
		const std::vector<uint8> Box(FMesFont::GlyphBytes, 0xFF);
		TResult<FMesFont> Font = FMesFont::Parse(File, Box);
		REQUIRE(Font);
		Font->SetFineGlyphs(std::make_shared<const FFineGlyphs>(FFineGlyphs::Make(2, 16)), {{0x10, 4}, {0x11, 5}, {0x12, 6}});
		return *Font;
	}

	FVramImage TextImage(int16 X, int16 Y, int16 Width)
	{
		FVramImage Image;
		Image.Rect = {X, Y, Width, FMesFont::CellHeight};
		Image.Blank(static_cast<std::size_t>(Width) * FMesFont::CellHeight);
		return Image;
	}

	uint32 MarkAt(const FVram& Vram, int32 X, int32 Y)
	{
		const std::span<const uint32> Marks = Vram.GlyphMarks();
		return Marks.empty() ? 0 : Marks[static_cast<std::size_t>(Y * FVram::Width + X)];
	}

	void Set(FRgbaPicture& Picture, int32 X, int32 Y, std::array<uint8, 4> Colour)
	{
		std::copy(Colour.begin(), Colour.end(), Picture.Pixels.begin() + static_cast<std::ptrdiff_t>((Y * Picture.Width + X) * 4));
	}
}

TEST_CASE("A fine letter lies a pixel right and down in its cell, its outline a pixel round it with round corners", "[Text][Assets]")
{
	constexpr int32 Scale = 8;
	FFineGlyphs Glyphs = FFineGlyphs::Make(Scale, 20);
	CHECK(Glyphs.Width == 16 * 12 * Scale);
	CHECK(Glyphs.Height == 2 * 13 * Scale);
	// A block of the game's pixels 3 to 5 across and 4 to 6 down.
	Glyphs.Draw(17, Letter(Scale, [](int32 X, int32 Y) { return X >= 3 * Scale && X < 6 * Scale && Y >= 4 * Scale && Y < 7 * Scale; }));
	constexpr int32 Left = 4 * Scale;
	constexpr int32 Top = 5 * Scale;
	constexpr int32 Right = 7 * Scale - 1;
	constexpr int32 Middle = Left + Scale;
	CHECK(TexelOf(Glyphs, 17, Left, Top) == std::array<int32, 2>{255, 255});
	CHECK(TexelOf(Glyphs, 17, Right, Top) == std::array<int32, 2>{255, 255});
	CHECK(TexelOf(Glyphs, 17, Left - 1, Middle + 5) == std::array<int32, 2>{0, 255});
	CHECK(TexelOf(Glyphs, 17, Left - Scale, Middle + 5) == std::array<int32, 2>{0, 255});
	CHECK(TexelOf(Glyphs, 17, Left - Scale - 1, Middle + 5) == std::array<int32, 2>{0, 0});
	CHECK(TexelOf(Glyphs, 17, Right + Scale, Middle + 5) == std::array<int32, 2>{0, 255});
	CHECK(TexelOf(Glyphs, 17, Right + Scale + 1, Middle + 5) == std::array<int32, 2>{0, 0});
	// The corner of the square the game's own outline would fill is empty, what lies within a pixel of the letter's corner is not.
	CHECK(TexelOf(Glyphs, 17, Left - Scale, Top - Scale)[1] == 0);
	CHECK(TexelOf(Glyphs, 17, Left - Scale / 2, Top - Scale / 2)[1] == 255);
	// Nothing in the cells beside it.
	CHECK(TexelOf(Glyphs, 16, 12 * Scale - 1, Middle) == std::array<int32, 2>{0, 0});
	CHECK(TexelOf(Glyphs, 1, Middle, 13 * Scale - 1) == std::array<int32, 2>{0, 0});
}

TEST_CASE("A fine letter's outline follows a smoothed edge, and is cut to the cell", "[Text][Assets]")
{
	constexpr int32 Scale = 4;
	FFineGlyphs Glyphs = FFineGlyphs::Make(Scale, 16);
	// The last two pixels of a row's width, their first column half covered.
	std::vector<uint8> Edge = Letter(Scale, [](int32 X, int32 Y) { return X >= 10 * Scale && Y >= 4 * Scale && Y < 7 * Scale; });
	for (int32 Y = 4 * Scale; Y < 7 * Scale; ++Y)
	{
		Edge[static_cast<std::size_t>(Y * LetterWidth * Scale + 10 * Scale)] = 128;
	}
	Glyphs.Draw(0, Edge);
	constexpr int32 First = 11 * Scale;
	constexpr int32 Middle = 6 * Scale;
	CHECK(TexelOf(Glyphs, 0, First, Middle) == std::array<int32, 2>{128, 255});
	CHECK(TexelOf(Glyphs, 0, First - Scale + 1, Middle)[1] == 255);
	CHECK(TexelOf(Glyphs, 0, First - Scale, Middle)[1] == 128);
	CHECK(TexelOf(Glyphs, 0, First - Scale - 1, Middle)[1] == 0);
	// The letter's own last pixel lies past the cell: the next cell stays empty.
	CHECK(TexelOf(Glyphs, 0, 12 * Scale - 1, Middle) == std::array<int32, 2>{255, 255});
	CHECK(TexelOf(Glyphs, 1, 0, Middle) == std::array<int32, 2>{0, 0});
}

TEST_CASE("A magnified sheet is kept as it is drawn, for every font but one of variable widths", "[Text][Content][Assets]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FMesResident Text = Testing::LoadMesResident(*Disc);
	CHECK(Text.Font.FineGlyphs() == nullptr);
	const FRgbaPicture Small = MesFontSheet::Picture(Text.Font);
	const auto Same = FMesFontSheet::Read({}, &Small, nullptr);
	REQUIRE(Same);
	CHECK((*Same)->FineGlyphs() == nullptr);

	// Twice as large with one letter: a line half a pixel wide down the second column of A's cell (the font's code 20h).
	constexpr int32 Scale = 2;
	constexpr int32 CellOfA = 0x20 - 0x10;
	FRgbaPicture Picture{Small.Width * Scale, Small.Height * Scale, {}};
	Picture.Pixels.assign(static_cast<std::size_t>(Picture.Width * Picture.Height * 4), 0);
	for (int32 Y = 0; Y < 11 * Scale; ++Y)
	{
		Set(Picture, CellOfA % 16 * 12 * Scale + 3, CellOfA / 16 * 11 * Scale + Y, {255, 255, 255, 255});
	}
	const auto Sheet = FMesFontSheet::Read({}, &Picture, nullptr);
	REQUIRE(Sheet);
	REQUIRE((*Sheet)->FineGlyphs() != nullptr);
	CHECK_FALSE((*Sheet)->HasOutlines());
	(*Sheet)->DrawInto(Text.Font, FMesFont(Text.Font));
	REQUIRE(Text.Font.FineGlyphs() == (*Sheet)->FineGlyphs());
	CHECK(Text.Font.FineCell({0, 0x20}) == CellOfA);
	CHECK(Text.Font.FineCell({0xFE, 0x01}) == 0xFE - 0x10 + 1);
	CHECK(Text.Font.FineCell({0xFF, 0xFF}) == 299);
	CHECK(Text.Font.FineCell({0, 0x0F}) == -1);
	const FFineGlyphs& Fine = *Text.Font.FineGlyphs();
	CHECK(TexelOf(Fine, CellOfA, Scale + 3, 6) == std::array<int32, 2>{255, 255});
	CHECK(TexelOf(Fine, CellOfA, Scale + 2, 6) == std::array<int32, 2>{0, 255});

	FMesResident Variable = Testing::LoadMesResident(*Disc);
	Variable.Font.SetVariableWidths({});
	(*Sheet)->DrawInto(Variable.Font, Text.Font);
	CHECK(Variable.Font.FineGlyphs() == nullptr);
}

TEST_CASE("A sheet with light and dark parts has its own outlines: the letters are the light ones", "[Text][Assets]")
{
	constexpr int32 Scale = 4;
	FRgbaPicture Picture{16 * 12 * Scale, MesFontSheet::Rows() * 11 * Scale, {}};
	Picture.Pixels.assign(static_cast<std::size_t>(Picture.Width * Picture.Height * 4), 0);
	// In the first cell a white pixel of the game's inside a black square a quarter pixel larger.
	for (int32 Y = 3 * Scale - 1; Y <= 4 * Scale; ++Y)
	{
		for (int32 X = 3 * Scale - 1; X <= 4 * Scale; ++X)
		{
			const bool bLetter = X >= 3 * Scale && X < 4 * Scale && Y >= 3 * Scale && Y < 4 * Scale;
			Set(Picture, X, Y, bLetter ? std::array<uint8, 4>{255, 255, 255, 255} : std::array<uint8, 4>{0, 0, 0, 255});
		}
	}
	const auto Sheet = FMesFontSheet::Read({}, &Picture, nullptr);
	REQUIRE(Sheet);
	CHECK((*Sheet)->HasOutlines());
	const FFineGlyphs& Fine = *(*Sheet)->FineGlyphs();
	constexpr int32 First = 4 * Scale;
	CHECK(TexelOf(Fine, 0, First, First) == std::array<int32, 2>{255, 255});
	CHECK(TexelOf(Fine, 0, First - 1, First) == std::array<int32, 2>{0, 255});
	CHECK(TexelOf(Fine, 0, First - 1, First - 1) == std::array<int32, 2>{0, 255});
	CHECK(TexelOf(Fine, 0, First - 2, First) == std::array<int32, 2>{0, 0});
	// Where the game's pixels are drawn after all, the letter is the white pixel alone.
	CHECK((*Sheet)->Glyphs().front().second == FMesFont::FGlyphRows{0, 0, 0, 0x1000, 0, 0, 0, 0, 0, 0, 0});

	// Dark letters alone are letters, as in any colour.
	for (std::size_t Pixel = 0; Pixel < Picture.Pixels.size(); Pixel += 4)
	{
		std::fill_n(Picture.Pixels.begin() + static_cast<std::ptrdiff_t>(Pixel), 3, uint8{0});
	}
	const auto Dark = FMesFontSheet::Read({}, &Picture, nullptr);
	REQUIRE(Dark);
	CHECK_FALSE((*Dark)->HasOutlines());
	CHECK(TexelOf(*(*Dark)->FineGlyphs(), 0, First - 1, First - 1)[0] == 255);
}

TEST_CASE("A glyph typed into a text image is marked in its line alone, over what the one before left", "[Text][Vram]")
{
	const FMesFont Font = FineFont();
	FVramImage Image = TextImage(320, 64, 8);
	const FMesImage Typed = MesImageOf(&Font, Image);
	REQUIRE(Typed.Marks.size() == Image.Units.size());
	// A narrow glyph, another two units on, and in the odd line a wide one.
	DrawMesGlyph(&Font, {0, 0x10}, Typed, 0, 0);
	DrawMesGlyph(&Font, {0, 0x11}, Typed, 2, 0);
	DrawMesGlyph(&Font, {0, 0x12}, Typed, 1, 1);
	// A glyph the finer font lacks takes the marks from under it.
	DrawMesGlyph(&Font, {0, 0x40}, Typed, 5, 1);
	FVram Vram;
	CHECK(Vram.GlyphMarks().empty());
	Vram.Upload(Image);
	REQUIRE(Vram.GlyphMarks().size() == static_cast<std::size_t>(FVram::Width) * FVram::Height);
	CHECK(Vram.GlyphFont() == Font.FineGlyphs());
	constexpr int32 Row = 7;
	const auto Even = [](int32 Cell, int32 Column) { return static_cast<uint32>(GlyphMark::Of(Cell, Column, Row)); };
	const auto Odd = [](int32 Cell, int32 Column) { return static_cast<uint32>(GlyphMark::Of(Cell, Column, Row)) << 16; };
	CHECK(MarkAt(Vram, 320, 64 + Row) == Even(4, 0));
	CHECK(MarkAt(Vram, 321, 64 + Row) == (Even(4, 1) | Odd(6, 0)));
	CHECK(MarkAt(Vram, 322, 64 + Row) == (Even(5, 0) | Odd(6, 1)));
	CHECK(MarkAt(Vram, 323, 64 + Row) == (Even(5, 1) | Odd(6, 2)));
	CHECK(MarkAt(Vram, 324, 64 + Row) == Even(5, 2));
	CHECK(MarkAt(Vram, 325, 64 + Row) == 0);
	CHECK(MarkAt(Vram, 319, 64 + Row) == 0);
	CHECK(MarkAt(Vram, 320, 64 + 13) == 0);

	// An image emptied has no marks, and leaves none where it is uploaded.
	Image.Blank();
	Vram.Upload(Image);
	CHECK(std::all_of(Vram.GlyphMarks().begin(), Vram.GlyphMarks().end(), [](uint32 Mark) { return Mark == 0; }));
}

TEST_CASE("VRAM's glyph marks go where their units are copied, and with whatever is uploaded over them", "[Vram]")
{
	const FMesFont Font = FineFont();
	FVramImage Image = TextImage(0, 0, 3);
	DrawMesGlyph(&Font, {0, 0x12}, MesImageOf(&Font, Image), 0, 0);
	FVram Vram;
	Vram.Upload(Image);
	const uint32 Middle = MarkAt(Vram, 1, 6);
	CHECK(Middle == GlyphMark::Of(6, 1, 6));
	FVramImage Copied = Image;
	Copied.Rect.X = 100;
	Copied.Rect.Y = 200;
	Copied.Glyphs = {};
	Vram.UploadCopy(Copied, Image.Rect);
	CHECK(MarkAt(Vram, 101, 206) == Middle);
	CHECK(MarkAt(Vram, 1, 6) == Middle);
	Vram.Upload({{1, 0, 1, 7}, std::vector<uint16>(7, 0)});
	CHECK(MarkAt(Vram, 1, 6) == 0);
	CHECK(MarkAt(Vram, 1, 7) == GlyphMark::Of(6, 1, 7));
	CHECK(MarkAt(Vram, 2, 6) == GlyphMark::Of(6, 2, 6));
	FVramImage Cleared = Image;
	Vram.UploadFill(Cleared);
	CHECK(MarkAt(Vram, 2, 6) == 0);
	CHECK(MarkAt(Vram, 101, 206) == Middle);
}

TEST_CASE("Text in the game's own font marks nothing", "[Text][Vram]")
{
	FMesFont Font = FineFont();
	Font.SetFineGlyphs(nullptr, {});
	FVramImage Image = TextImage(0, 0, 3);
	Image.Glyphs.Marks.assign(Image.Units.size(), 5);
	DrawMesGlyph(&Font, {0, 0x12}, MesImageOf(&Font, Image), 0, 0);
	CHECK(Image.Glyphs.Marks.empty());
	FVram Vram;
	Vram.Upload(Image);
	CHECK(Vram.GlyphMarks().empty());
}
