#include "Field/FieldMap.h"
#include "Field/FieldScriptFixes.h"
#include "Game/ChapterTitles.h"
#include "Game/FieldProgram.h"
#include "Game/OriginalSave.h"
#include "Game/SaveStore.h"
#include "Game/SaveWrite.h"
#include "Formats/StrBitstream.h"
#include "Foundation/LittleEndian.h"
#include "Graphics/Mdec.h"
#include "Media/GameFileIndex.h"
#include "Media/GameMovies.h"
#include "Media/MemoryCard.h"
#include "Media/MovieStream.h"
#include "Media/PsxExecutable.h"
#include "Menu/MenuGameMenus.h"
#include "Menu/MenuResources.h"
#include "Menu/MenuSaveCards.h"
#include "Menu/MenuSaveHeader.h"
#include "Support/GameDiscs.h"
#include "Support/GameLoopSession.h"
#include "Support/GameText.h"
#include "Text/MesCharacters.h"
#include "Text/MesText.h"
#include "Text/ShiftJisText.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <numeric>
#include <set>
#include <string>

using namespace Weltall;

// The original Japanese release played whole: its boot, its new game, its chapters, its saves and the port's fixes on its maps.
namespace
{
	constexpr FPadState CircleHeld{FPadState::Bit(EPadButton::Circle)};
	constexpr uint16 TitleMap = 490;

	struct FDiscFiles
	{
		std::optional<FPsxExecutable> Executable;
		std::optional<FGameFileIndex> Index;
	};

	FDiscFiles FilesOf(const FIso9660& Disc)
	{
		auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		return {std::move(*Executable), std::move(*Index)};
	}

	std::vector<uint8> CodeOf(const FIso9660& Disc, const FGameFileIndex& Index, int32 Map, const FEventOptions* Fixed)
	{
		const auto Loaded = LoadFieldMap(Disc.Image(), Index, Map);
		REQUIRE(Loaded);
		auto Scripts = FEventScripts::Parse(Loaded->EventScripts);
		REQUIRE(Scripts);
		if (Fixed != nullptr)
		{
			ApplyFieldScriptFixes(Map, *Scripts, *Fixed);
		}
		return {Scripts->Code(), Scripts->Code() + Scripts->CodeSize()};
	}
}

TEST_CASE("The Japanese release powers on into its logos, shows no notice and starts a new game with Circle", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::JapanDisc1);
	auto Game = Testing::FGameLoopSession::Start(*Disc);
	FMenuGameMenus Menus(*Game->Executable);
	Game->Session->SetMenus(&Menus);
	Game->PowerOn();
	FGameLoop& Loop = *Game->Loop;
	Game->RunUntil([&] { return Loop.Stage() != EGameLoopStage::Boot; }, 5);
	REQUIRE(Loop.Program() == EGameProgram::Movie);
	// Circle skips the logos, where the American release takes Cross.
	Game->RunUntil([&] { return Loop.Program() == EGameProgram::Field; }, 300, CircleHeld);
	REQUIRE(Loop.Program() == EGameProgram::Field);
	CHECK(Loop.Field()->Runtime().Context().RunningMap == TitleMap);
	// Circle opens the title's menu; New Game is above its first command.
	Game->RunUntil([&] { return Menus.Running() != nullptr; }, 600, CircleHeld);
	Game->RunUntil([Frame = Game->Frames, &Game] { return Game->Frames > Frame + 40; }, 60);
	REQUIRE_FALSE(Game->Frame(FPadState{FPadState::Bit(EPadButton::Up)}));
	REQUIRE_FALSE(Game->Frame(FPadState{}));
	REQUIRE_FALSE(Game->Frame(CircleHeld));
	Game->RunUntil([&] { return Menus.Running() == nullptr; }, 200);
	Game->RunUntil([&] { return Loop.Field()->Movie() != nullptr; }, 600);
	const int32 Runs = Loop.ProgramRuns();
	Game->RunUntil([&] { return Loop.ProgramRuns() != Runs; }, 200, CircleHeld);
	REQUIRE(Loop.Program() == EGameProgram::Field);
	CHECK(Loop.Field()->Runtime().Context().RunningMap == 4);
	Game->RunUntil([&] { return Loop.Field()->Runtime().Context().bFieldRunning; }, 100);
	CHECK(Loop.Stage() == EGameLoopStage::Program);
}

TEST_CASE("The Japanese release's chapters are the American's by the story, their titles readable in its font", "[Game][Content]")
{
	REQUIRE_DISC(Japanese, EDiscRelease::JapanDisc1);
	REQUIRE_DISC(Usa, EDiscRelease::UsaDisc1);
	const FDiscFiles Files = FilesOf(*Japanese);
	const auto Titles = FChapterTitles::Read(Japanese->Image(), *Files.Index);
	REQUIRE(Titles);
	const FDiscFiles UsaFiles = FilesOf(*Usa);
	const auto UsaTitles = FChapterTitles::Read(Usa->Image(), *UsaFiles.Index);
	REQUIRE(UsaTitles);
	REQUIRE(Titles->Chapters().size() == UsaTitles->Chapters().size());
	const FMesFont& Font = Testing::LoadMesResident(*Japanese).Font;
	for (std::size_t Chapter = 0; Chapter < Titles->Chapters().size(); ++Chapter)
	{
		const FChapter& Read = Titles->Chapters()[Chapter];
		CHECK(Read.FirstProgress == UsaTitles->Chapters()[Chapter].FirstProgress);
		INFO(Read.Title);
		CHECK(MesCodesOfText(Read.Title, FMesCharacters::Of(Font.Encoding())));
	}
	CHECK(Titles->Chapters()[0].Title == "はじまりは、山奥の村ラハン");
	// A console draws the title's kanji its font lacks from its own.
	CHECK(Titles->Chapters()[14].Title == "王都アヴェ　あらしを呼ぶ大武会");
}

TEST_CASE("Text goes into Shift-JIS and back", "[Text]")
{
	const auto Written = ShiftJisOfText("撃墜！！　大樹海に消えて");
	REQUIRE(Written);
	CHECK(Written->size() == 24);
	CHECK(TextOfShiftJis(*Written) == "撃墜！！　大樹海に消えて");
	const auto Plain = ShiftJisOfText("Lahan Village");
	REQUIRE(Plain);
	CHECK(TextOfShiftJis(*Plain) == "Lahan Village");
	CHECK_FALSE(ShiftJisOfText("é"));
}

TEST_CASE("The port's fixes of the maps' scripts and their chapter cards' places hold on the Japanese release", "[Field][Content]")
{
	const std::set<int32> SecondDiscs{618, 670, 682, 697};
	const FEventOptions Original = FEventOptions::Original();
	const FEventOptions All;
	for (const int32 Map : {50, 95, 104, 118, 123, 124, 211, 272, 281, 287, 618, 670, 697})
	{
		const bool bSecond = SecondDiscs.contains(Map);
		REQUIRE_DISC(Japanese, bSecond ? EDiscRelease::JapanDisc2 : EDiscRelease::JapanDisc1);
		REQUIRE_DISC(Usa, bSecond ? EDiscRelease::UsaDisc2 : EDiscRelease::UsaDisc1);
		const auto Changed = [&](const FIso9660& Disc) {
			const FDiscFiles Files = FilesOf(Disc);
			const std::vector<uint8> Before = CodeOf(Disc, *Files.Index, Map, &Original);
			const std::vector<uint8> After = CodeOf(Disc, *Files.Index, Map, &All);
			int32 Count = 0;
			for (std::size_t At = 0; At < Before.size(); ++At)
			{
				Count += Before[At] != After[At] ? 1 : 0;
			}
			return Count;
		};
		INFO("map " << Map);
		// Map 618's film ends well there.
		CHECK(Changed(*Japanese) == (Map == 618 ? 0 : Changed(*Usa)));
	}
	// Lahan's burning and the scenes of the other cards wait at the same instructions.
	struct FCue
	{
		int32 Map;
		std::size_t Usa;
		std::size_t Japanese;
	};
	for (const FCue Cue : {FCue{2, 0x449, 0x43E}, FCue{610, 0x16B, 0x16B}, FCue{453, 0x145, 0x145}, FCue{467, 0xCE, 0xCE}, FCue{682, 0x3FE, 0x3FE}})
	{
		const bool bSecond = SecondDiscs.contains(Cue.Map);
		REQUIRE_DISC(Japanese, bSecond ? EDiscRelease::JapanDisc2 : EDiscRelease::JapanDisc1);
		REQUIRE_DISC(Usa, bSecond ? EDiscRelease::UsaDisc2 : EDiscRelease::UsaDisc1);
		const std::vector<uint8> Theirs = CodeOf(*Japanese, *FilesOf(*Japanese).Index, Cue.Map, nullptr);
		const std::vector<uint8> Ours = CodeOf(*Usa, *FilesOf(*Usa).Index, Cue.Map, nullptr);
		INFO("map " << Cue.Map);
		CHECK(std::equal(Ours.begin() + static_cast<std::ptrdiff_t>(Cue.Usa) - 8, Ours.begin() + static_cast<std::ptrdiff_t>(Cue.Usa) + 8,
			Theirs.begin() + static_cast<std::ptrdiff_t>(Cue.Japanese) - 8));
	}
}

TEST_CASE("The second film of map 618's three stops on its white end, which a black picture follows on the USA release alone", "[Field][Content]")
{
	constexpr int32 Map = 618;
	constexpr std::size_t FilmAt = 0xC76;
	for (const EDiscRelease Release : {EDiscRelease::UsaDisc2, EDiscRelease::JapanDisc2})
	{
		REQUIRE_DISC(Disc, Release);
		INFO(DiscReleaseId(Release));
		const FDiscFiles Files = FilesOf(*Disc);
		const FEventOptions All;
		const std::vector<uint8> Code = CodeOf(*Disc, *Files.Index, Map, &All);
		const uint32 Sector = LittleEndian::ReadU16(Code, FilmAt);
		const uint32 End = LittleEndian::ReadU16(Code, FilmAt + 4);
		const auto Film = FindMovie(*Files.Index, LittleEndian::ReadU16(Code, FilmAt - 2));
		REQUIRE(Film);
		FMovieStream Stream(Disc->Image(), Film->FirstLba + Sector, Film->SectorCount - Sector);
		std::vector<int16> Sound;
		const auto Brightness = [&](uint32 Number) {
			for (;;)
			{
				auto Frame = Stream.NextFrame(Sound);
				REQUIRE(Frame);
				REQUIRE(Frame->has_value());
				if ((*Frame)->FrameNumber < Number)
				{
					continue;
				}
				REQUIRE((*Frame)->FrameNumber == Number);
				const auto Codes = DecodeStrBitstream((*Frame)->Bitstream, (*Frame)->Width, (*Frame)->Height);
				REQUIRE(Codes);
				const auto Picture = DecodeMdecPicture(*Codes, (*Frame)->Width, (*Frame)->Height, FMdecTables::Standard());
				REQUIRE(Picture);
				const int64 Sum = std::accumulate(Picture->Luma.begin(), Picture->Luma.end(), int64{0});
				return static_cast<int32>(Sum / static_cast<int64>(Picture->Luma.size())) >> MdecSampleFractionBits;
			}
		};
		const int32 Stops = Brightness(End);
		const int32 Follows = Brightness(End + 1);
		CHECK(Stops > 100);
		CHECK((Follows < -100) == (Release == EDiscRelease::UsaDisc2));
	}
}

TEST_CASE("The Japanese release's saves are named and titled as its own, and a card's take their numbers from its order", "[Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::JapanDisc1);
	const FMesResident Resident = Testing::LoadMesResident(*Disc);
	const FDiscFiles Files = FilesOf(*Disc);
	const auto Resources = FMenuResources::Load(Disc->Image(), *Files.Index, *Files.Executable);
	REQUIRE(Resources);
	CHECK(Resources->IsJapanese());
	CHECK(Resources->WeighsInKilograms());
	auto NewGame = LoadNewGameState(Disc->Image(), *Files.Index, Resident.NameTables);
	REQUIRE(NewGame);
	// 12 hours, 34 minutes and 56 seconds.
	constexpr uint32 PlayTime = ((12 * 60 + 34) * 60 + 56) * 60;
	NewGame->SetPlayTime(PlayTime);
	const FOriginalSave Save = WriteOriginalSave(*NewGame, 0, 0, Resident.NameTables, Resident.Font.LeadByte());
	CHECK(FOriginalSave::FileName(true, 4, PlayTime) == "BISLPS-0116001234564");
	CHECK(FOriginalSave::FileName(false, 4, PlayTime) == "BASLUS-006644");
	const auto Header = MenuSaveHeader(*Resources, 0, Save.Data());
	constexpr std::size_t TitleAt = 4;
	CHECK(TextOfShiftJis(std::span<const uint8>(Header).subspan(TitleAt, 12)) == "ゼノギアス／");
	const std::span<const uint8> Time = std::span<const uint8>(Header).subspan(TitleAt + 12, 18);
	const auto Expected = ShiftJisOfText("012:34:56");
	REQUIRE(Expected);
	CHECK(std::ranges::equal(Time, *Expected));
	CHECK(TextOfShiftJis(std::span<const uint8>(Header).subspan(TitleAt + 32, 30)) == "はじまりは、山奥の村ラハン");

	// Two saves of a console's, which carry no number.
	std::vector<uint8> Blocks(Header.begin(), Header.end());
	Blocks.insert(Blocks.end(), Save.Data().begin(), Save.Data().end());
	const std::array Cards{FCardSave{FOriginalSave::FileName(true, 0, PlayTime), Blocks}, FCardSave{FOriginalSave::FileName(true, 1, PlayTime), Blocks}};
	const auto Card = WriteMemoryCardImage(Cards);
	REQUIRE(Card);
	const auto Read = ReadCardImageSaves(*Card, true);
	REQUIRE(Read);
	REQUIRE(Read->size() == 2);
	CHECK((*Read)[0].CardSlot() == 0);
	CHECK((*Read)[1].CardSlot() == 1);
	const auto NotOurs = ReadCardImageSaves(*Card);
	REQUIRE(NotOurs);
	CHECK(NotOurs->empty());
}
