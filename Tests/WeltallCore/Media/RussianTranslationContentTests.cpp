#include "Battle/BattleEvent.h"
#include "Field/FieldMap.h"
#include "Formats/StrBitstream.h"
#include "Media/DiscIdentification.h"
#include "Media/GameFileIndex.h"
#include "Media/GameMovies.h"
#include "Media/MovieStream.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"
#include "Text/MesCharacters.h"
#include "Text/MesText.h"
#include "Text/MessageTable.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace Weltall;

// The Russian translation (RGR and Timber Maniacs), as its players have it: images of the USA's files on file systems of
// their own, whose program is named XENOGEAR.EXE. The folder WELTALL_RUSSIAN_GAMES names holds them.

namespace
{
	constexpr std::array<std::pair<EDiscRelease, int32>, 2> DiscNumbers{std::pair{EDiscRelease::UsaDisc1, 1}, std::pair{EDiscRelease::UsaDisc2, 2}};

	FGameFileIndex IndexOf(const FIso9660& Disc)
	{
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		return std::move(*Index);
	}

	struct FMessageCensus
	{
		int32 Maps = 0;
		int32 Messages = 0;
		/** Those with more than four lines a page, which its field gives a window beside a face too. */
		int32 Tall = 0;
		/** Those whose window is as wide and tall as the text in it. */
		int32 SizedByTheirText = 0;
		/** Those with a Cyrillic letter that is no Latin one's look-alike. */
		int32 InCyrillic = 0;
	};

	/** Every field message of the disc, each read back from its text. */
	FMessageCensus FieldMessages(const FIso9660& Disc)
	{
		const FGameFileIndex Index = IndexOf(Disc);
		const FMesCharacters& Characters = FMesCharacters::Russian();
		FMessageCensus Census;
		for (int32 Number = 0; Number < FieldMapCount; ++Number)
		{
			const auto Archive = LoadFieldArchive(Disc.Image(), Index, Number);
			if (!Archive)
			{
				continue;
			}
			INFO("map " << Number);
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
				const FMesExtent Extent = MesExtentOfCodes(Stored, FMesEncoding::Russian());
				Census.SizedByTheirText += Extent.WidthUnits == Table->WidthUnits(Message) && Extent.Lines == Table->Lines(Message);
				Census.Tall += Table->Lines(Message) > 4;
				Census.InCyrillic += Text.find("и") != std::string::npos || Text.find("л") != std::string::npos || Text.find("н") != std::string::npos;
				++Census.Messages;
			}
		}
		return Census;
	}

	/** The frames a movie streams whole, in order, each one's picture expanded. */
	std::vector<uint32> FramesOf(const FIso9660& Disc, const FMovieLocation& Location)
	{
		FMovieStream Stream(Disc.Image(), Location.FirstLba, Location.SectorCount);
		std::vector<int16> Sound;
		std::vector<uint32> Frames;
		for (;;)
		{
			auto Frame = Stream.NextFrame(Sound);
			REQUIRE(Frame);
			if (!Frame->has_value())
			{
				return Frames;
			}
			INFO("frame " << (*Frame)->FrameNumber);
			REQUIRE(DecodeStrBitstream((*Frame)->Bitstream, (*Frame)->Width, (*Frame)->Height));
			Frames.push_back((*Frame)->FrameNumber);
		}
	}
}

TEST_CASE("The Russian translation's discs play as their USA releases, patched, in its own letters", "[Media][Content]")
{
	for (const auto& [Release, Number] : DiscNumbers)
	{
		REQUIRE_RUSSIAN_DISC(Disc, Release);
		const TResult<FDiscIdentity> Identity = IdentifyDisc(*Disc);
		REQUIRE(Identity);
		CHECK(Identity->Release == Release);
		CHECK(Identity->DiscNumber == Number);
		CHECK(Identity->bPatched);
		CHECK_FALSE(Identity->bJapaneseCommands);
		CHECK(IndexOf(*Disc).IsRussian());
		const FMesFont Font = Testing::LoadMesResident(*Disc).Font;
		REQUIRE(Font.Encoding().IsRussian());
		// Its letters draw within their 8 pixels, as the font's other narrow glyphs.
		for (int32 Code = FMesEncoding::Russian().FirstLetter; Code < FMesEncoding::Russian().PastLetters; ++Code)
		{
			INFO("glyph " << Code);
			const FMesCode Glyph{0, static_cast<uint8>(Code)};
			CHECK(Font.WidthUnits(Glyph) == 2);
			const std::optional<FMesFont::FGlyphRows> Rows = Font.Rows(Glyph);
			REQUIRE(Rows);
			CHECK(std::any_of(Rows->begin(), Rows->end(), [](uint16 Row) { return Row != 0; }));
			CHECK(std::all_of(Rows->begin(), Rows->end(), [](uint16 Row) { return (Row & 0x01FF) == 0; }));
		}
		for (const EPadButton Button : {EPadButton::Circle, EPadButton::Square, EPadButton::Triangle, EPadButton::Cross})
		{
			const auto& Buttons = FMesEncoding::Russian().Buttons;
			CHECK(std::any_of(Buttons.begin(), Buttons.end(), [&](FMesCode Code) { return Font.FaceButton(Code) == Button; }));
		}
	}
	if (const FIso9660* Usa = Testing::FindDisc(EDiscRelease::UsaDisc1))
	{
		CHECK_FALSE(IndexOf(*Usa).IsRussian());
	}
}

TEST_CASE("Every map of the Russian translation loads, and its messages read back from their text", "[Field][Content]")
{
	SECTION("disc 1")
	{
		REQUIRE_RUSSIAN_DISC(Disc, EDiscRelease::UsaDisc1);
		const FMessageCensus Census = FieldMessages(*Disc);
		CHECK(Census.Maps == FieldMapCount);
		CHECK(Census.Messages == 18182);
		CHECK(Census.Tall == 2480);
		CHECK(Census.SizedByTheirText == 8343);
		CHECK(Census.InCyrillic == 15088);
	}
	SECTION("disc 2")
	{
		REQUIRE_RUSSIAN_DISC(Disc, EDiscRelease::UsaDisc2);
		const FMessageCensus Census = FieldMessages(*Disc);
		CHECK(Census.Maps == 205);
		CHECK(Census.Messages == 6154);
		CHECK(Census.Tall == 1170);
		CHECK(Census.SizedByTheirText == 3018);
		CHECK(Census.InCyrillic == 4680);
	}
}

TEST_CASE("Every movie of the Russian translation streams as far as the USA disc's", "[Media][Content]")
{
	// Where disc 1's movie 6 encoded anew meets the original's end, a frame is cut short: the one after the last the game plays.
	constexpr int32 JoinedMovie = 6;
	constexpr uint32 CutFrame = 301;
	for (const auto& [Release, Number] : DiscNumbers)
	{
		REQUIRE_RUSSIAN_DISC(Disc, Release);
		REQUIRE_DISC(Usa, Release);
		const FGameFileIndex Index = IndexOf(*Disc);
		const FGameFileIndex UsaIndex = IndexOf(*Usa);
		int32 Movies = 0;
		for (;; ++Movies)
		{
			INFO("disc " << Number << " movie " << Movies);
			const auto Location = FindMovie(Index, Movies);
			const auto UsaLocation = FindMovie(UsaIndex, Movies);
			REQUIRE(Location.has_value() == UsaLocation.has_value());
			if (!Location)
			{
				break;
			}
			std::vector<uint32> Expected = FramesOf(*Usa, *UsaLocation);
			if (Number == 1 && Movies == JoinedMovie)
			{
				std::erase(Expected, CutFrame);
			}
			CHECK(FramesOf(*Disc, *Location) == Expected);
		}
		CHECK(Movies == (Number == 1 ? 17 : 12));
	}
}

TEST_CASE("The Russian translation's battle events are typed as its program types them", "[Battle][Content]")
{
	for (const auto& [Release, Number] : DiscNumbers)
	{
		REQUIRE_RUSSIAN_DISC(Disc, Release);
		const auto Archive = FBattleEventArchive::Load(Disc->Image(), IndexOf(*Disc));
		REQUIRE(Archive);
		CHECK(Archive->Layout() == EBattleMessageLayout::Russian);
	}
}
