#include "Field/FieldMap.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"
#include "Text/MesButtonWords.h"
#include "Text/MesGlyphs.h"
#include "Text/MesText.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	struct FMessageCensus
	{
		int32 Maps = 0;
		int32 Messages = 0;
		/** The messages whose window is their text's own widest line and tallest page. */
		int32 SizedByTheirText = 0;
		/** The messages with a code that has neither a character nor a mark of its own word: the font's second hyphen, in the makers' test rooms. */
		int32 WithRawCodes = 0;
	};

	bool HasRawCode(const std::string& Text)
	{
		const auto IsHex = [](char Character) { return (Character >= '0' && Character <= '9') || (Character >= 'A' && Character <= 'F'); };
		for (std::size_t Open = Text.find('{'); Open != std::string::npos; Open = Text.find('{', Open + 1))
		{
			const std::size_t Close = Text.find('}', Open);
			if (std::all_of(Text.begin() + static_cast<std::ptrdiff_t>(Open + 1), Text.begin() + static_cast<std::ptrdiff_t>(Close), IsHex))
			{
				return true;
			}
		}
		return false;
	}

	FMessageCensus RoundTrip(const FIso9660& Disc)
	{
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		const FMesEncoding& Encoding = FMesEncoding::Japanese();
		const FMesCharacters& Characters = FMesCharacters::Japanese();
		FMessageCensus Census;
		for (int32 Number = 0; Number < FieldMapCount; ++Number)
		{
			const auto Archive = LoadFieldArchive(Disc.Image(), *Index, Number);
			if (!Archive)
			{
				continue;
			}
			const auto Table = FMessageTable::Parse(Archive->Section(EFieldSection::Messages));
			REQUIRE(Table);
			++Census.Maps;
			for (int32 Message = 0; Message < Table->Count(); ++Message)
			{
				const std::span<const uint8> Stored = Table->String(Message);
				const std::string Text = MesTextOfCodes(Stored, Characters);
				const auto Codes = MesCodesOfText(Text, Characters);
				if (!Codes || Codes->size() > Stored.size() || !std::equal(Codes->begin(), Codes->end(), Stored.begin()))
				{
					FAIL("map " << Number << " message " << Message << ": " << Text);
				}
				if (HasRawCode(Text))
				{
					++Census.WithRawCodes;
				}
				const FMesExtent Extent = MesExtentOfCodes(Stored, Encoding);
				Census.SizedByTheirText += Extent.WidthUnits == Table->WidthUnits(Message) && Extent.Lines == Table->Lines(Message);
				++Census.Messages;
			}
		}
		return Census;
	}

	/** A glyph's pixels as text, a line a row. */
	std::string Drawn(const FMesFont& Font, FMesCode Code)
	{
		const auto Rows = Font.Rows(Code);
		REQUIRE(Rows);
		std::string Lines = "\n";
		for (const uint16 Row : *Rows)
		{
			for (int32 Column = 0; Column < 8; ++Column)
			{
				Lines += (Row & 0x8000 >> Column) != 0 ? '#' : '.';
			}
			Lines += '\n';
		}
		return Lines;
	}

	std::vector<FMesPlacedGlyph> Typed(std::string_view Text)
	{
		const auto Codes = MesCodesOfText(Text, FMesCharacters::Japanese());
		REQUIRE(Codes);
		std::vector<FMesPlacedGlyph> Glyphs;
		for (const FMesCode Code : MesGlyphsOfCodes(*Codes, FMesEncoding::Japanese()))
		{
			Glyphs.push_back({Code, static_cast<int16>(3 * Glyphs.size())});
		}
		return Glyphs;
	}
}

TEST_CASE("Every map's messages on the Japanese release's discs read back from their text", "[Text][Content][Japanese]")
{
	SECTION("the first")
	{
		REQUIRE_DISC(Disc, EDiscRelease::JapanDisc1);
		const FMessageCensus Census = RoundTrip(*Disc);
		CHECK(Census.Maps == FieldMapCount);
		CHECK(Census.Messages == 17479);
		CHECK(Census.SizedByTheirText == 16136);
		CHECK(Census.WithRawCodes == 46);
	}
	SECTION("the second")
	{
		REQUIRE_DISC(Disc, EDiscRelease::JapanDisc2);
		const FMessageCensus Census = RoundTrip(*Disc);
		CHECK(Census.Maps == 205);
		CHECK(Census.Messages == 5957);
		CHECK(Census.SizedByTheirText == 5503);
		CHECK(Census.WithRawCodes == 34);
	}
}

TEST_CASE("The Japanese release's font has its buttons, its narrow glyphs and every plain character", "[Text][Content][Japanese]")
{
	REQUIRE_DISC(Disc, EDiscRelease::JapanDisc1);
	const FMesResident Text = Testing::LoadMesResident(*Disc);
	REQUIRE(Text.Font.Encoding().IsJapanese());
	const FMesEncoding& Encoding = FMesEncoding::Japanese();
	constexpr std::array Buttons{EPadButton::Circle, EPadButton::Square, EPadButton::Triangle, EPadButton::Cross};
	for (std::size_t Index = 0; Index < Buttons.size(); ++Index)
	{
		CHECK(Text.Font.FaceButton(Encoding.Buttons[Index]) == Buttons[Index]);
	}
	for (int32 Character = ' '; Character < 0x7F; ++Character)
	{
		INFO(static_cast<char>(Character));
		const std::optional<FMesCode> English = MesCodeOfCharacter(static_cast<char>(Character));
		const std::optional<FMesCode> Code = Text.Font.CodeOf(static_cast<char>(Character));
		REQUIRE((!English || Code));
		if (Code)
		{
			CHECK(Text.Font.Rows(*Code).has_value());
			CHECK((Text.Font.WidthUnits(*Code) == 2 || Character == '#'));
			CHECK((Character == ' ' || Drawn(Text.Font, *Code).find('#') != std::string::npos));
		}
	}
	// What the font lacks is made of what it has.
	CHECK(Drawn(Text.Font, *Text.Font.CodeOf('Q')) == "\n"
		"........\n"
		".###....\n"
		"#...#...\n"
		"#...#...\n"
		"#...#...\n"
		"#...#...\n"
		"#...#...\n"
		"#.#.#...\n"
		"#..##...\n"
		".####...\n"
		"........\n");
	CHECK(Drawn(Text.Font, *Text.Font.CodeOf('q')) == "\n"
		"........\n"
		"........\n"
		"........\n"
		".##.#...\n"
		"#..##...\n"
		"#...#...\n"
		"#...#...\n"
		"#...#...\n"
		"#..##...\n"
		".##.#...\n"
		"....#...\n");
	CHECK(Drawn(Text.Font, *Text.Font.CodeOf('\'')) == "\n"
		".##.....\n"
		".##.....\n"
		"..#.....\n"
		".#......\n"
		"........\n"
		"........\n"
		"........\n"
		"........\n"
		"........\n"
		"........\n"
		"........\n");
	// The narrow glyphs are those the encoding names, as the text's sizes count them.
	for (int32 Code = 0x10; Code < Encoding.LeadByte; ++Code)
	{
		CHECK((Text.Font.WidthUnits({0, static_cast<uint8>(Code)}) == 2) == (Code < Encoding.FirstWideGlyph));
	}
	for (int32 Code = 0; Code < 0x100; ++Code)
	{
		CHECK((Text.Font.WidthUnits({Encoding.LeadByte, static_cast<uint8>(Code)}) == 2) == (Code < Encoding.SecondNarrow));
	}
}

TEST_CASE("Words written for the English font read alike in the Japanese one", "[Text][Japanese]")
{
	const auto English = MesCodesOfText("It's a Quiz: 100%\n{Circle}{more}{name 03}!");
	REQUIRE(English);
	const std::vector<uint8> Japanese = MesCodesFor(*English, FMesEncoding::Japanese());
	CHECK(MesTextOfCodes(Japanese, FMesCharacters::Japanese()) == "It's a Quiz: 100%\n{Circle}{more}{name 03}!");
	CHECK(MesCodesFor(*English, FMesEncoding::Usa()) == *English);
}

TEST_CASE("The Japanese text's buttons are found by their names, and its shapes only where they are buttons", "[Text][Japanese]")
{
	const FMesEncoding& Encoding = FMesEncoding::Japanese();
	std::vector<FMesButtonWord> Words;
	FindMesButtonWords(Typed("ここでＬ１ボタンか方向キーを"), Words, Encoding);
	REQUIRE(Words.size() == 2);
	CHECK(Words[0].Button == EPadButton::L1);
	CHECK(Words[0].FirstGlyph == 3);
	CHECK(Words[0].GlyphCount == 2);
	CHECK(Words[0].EndUnits == 15);
	CHECK(Words[1].bDirections);
	FindMesButtonWords(Typed("方向をスタートへ"), Words, Encoding);
	CHECK(Words.empty());

	CHECK(IsMesButtonGlyph(Typed("{Circle}ボタン"), 0, Encoding));
	CHECK(IsMesButtonGlyph(Typed("{Square}{Triangle}ボタン"), 0, Encoding));
	CHECK_FALSE(IsMesButtonGlyph(Typed("{Circle}{Circle}さん"), 0, Encoding));
	CHECK_FALSE(IsMesButtonGlyph(Typed("{Cross}"), 0, Encoding));
	CHECK(IsMesButtonGlyph(Typed("{Cross}"), 0, FMesEncoding::Usa()));
}
