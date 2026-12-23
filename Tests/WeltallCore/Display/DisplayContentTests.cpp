#include "Display/MovieDisplay.h"
#include "Display/NoticeDisplay.h"
#include "Display/OverlayDisplay.h"
#include "FakeDisplayDevice.h"
#include "Game/BootNotice.h"
#include "Game/StateNotice.h"
#include "Media/GameFileIndex.h"
#include "Media/MoviePlayer.h"
#include "Media/PsxExecutable.h"
#include "Sound/GameSoundSystem.h"
#include "Sound/SoundDriverTables.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

// The game's 2D programs and the port's overlays as the display's frames hold them.

namespace
{
	const FDisplayList& ListAt(const FDisplayFrame& Frame, std::size_t Layer)
	{
		REQUIRE(Frame.Layers.size() > Layer);
		const auto* const Part = std::get_if<FDisplayListPart>(&Frame.Layers[Layer]);
		REQUIRE(Part != nullptr);
		REQUIRE(Part->List != nullptr);
		return *Part->List;
	}

	uint8 Brightness(const FDrawList& List)
	{
		REQUIRE_FALSE(List.Primitives.empty());
		return List.Primitives.front().Corners[0].Color.R;
	}
}

TEST_CASE("The notice's frames blend from the vertical blank before and stay as they were captured", "[Display][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	auto Notice = FBootNotice::Load(*Executable, Disc->Image(), *Index);
	REQUIRE(Notice);

	Testing::FFakeDisplayDevice Device;
	FNoticeDisplay Display(Device);
	FDisplayFrame Frame;
	CHECK_FALSE(Display.Capture(1.0f, Frame));
	CHECK(Frame.Layers.empty());

	REQUIRE(Notice->Tick(0));
	Display.Follow(*Notice);
	REQUIRE(Display.Capture(0.5f, Frame));
	CHECK(Frame.Screen == FBootNotice::ScreenSize);
	const FDisplayList& First = ListAt(Frame, 0);
	CHECK(First.Screen == FBootNotice::ScreenSize);
	CHECK(First.Alpha == 0.5f);
	const uint8 FirstLevel = Brightness(First.Latest);
	CHECK(Brightness(First.Previous) == FirstLevel);
	CHECK(First.Matches.size() == First.Latest.Primitives.size());

	REQUIRE(Notice->Tick(0));
	Display.Follow(*Notice);
	FDisplayFrame Next;
	REQUIRE(Display.Capture(0.25f, Next));
	const FDisplayList& Second = ListAt(Next, 0);
	CHECK(Brightness(Second.Latest) > FirstLevel);
	CHECK(Brightness(Second.Previous) == FirstLevel);
	CHECK(Brightness(First.Latest) == FirstLevel);
	CHECK(First.Alpha == 0.5f);

	// Its one VRAM is followed at each vertical blank and draws both.
	REQUIRE(Device.Vrams.size() == 1);
	CHECK(Device.Vrams[0]->Follows == 2);
	CHECK(Second.Vram.get() == Device.Vrams[0].get());

	Display.Reset();
	Next.Clear();
	CHECK_FALSE(Display.Capture(1.0f, Next));
}

TEST_CASE("A movie's picture is made once for each picture the player shows and filter chosen", "[Display][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	const auto Tables = FSoundDriverTables::Read(*Executable);
	REQUIRE(Tables);
	FGameSoundSystem Sound(*Tables);
	constexpr uint32 MovieSectorBytes = 2336;
	const FIndexRecord Movie = Index->Records()[16];
	FMoviePlayer Player(Disc->Image(), {Movie.Lba, static_cast<uint32>(Movie.Size) / MovieSectorBytes}, {}, Sound);

	Testing::FFakeDisplayDevice Device;
	FMovieDisplay Display(Device);
	constexpr FScreenSize Screen{320, 240};
	constexpr FScreenRect Window{0, 10, 320, 216};
	FDisplayFrame Before;
	Display.Follow(Player, EMovieFilter::Upscaled);
	Display.Capture(Screen, Window, Before);
	CHECK(Before.Screen == Screen);
	REQUIRE(Before.Layers.size() == 1);
	const auto Black = std::get<std::shared_ptr<const FDisplayMovie>>(Before.Layers[0]);
	CHECK(Black->Window == Window);
	CHECK(Black->Picture == nullptr);

	const auto Started = Player.Start();
	REQUIRE(Started);
	Display.Follow(Player, EMovieFilter::Upscaled);
	Display.Follow(Player, EMovieFilter::Upscaled);
	CHECK(Device.PicturesMade == 1);
	Display.Follow(Player, EMovieFilter::Smooth);
	CHECK(Device.PicturesMade == 2);
	const uint32 Shown = Player.PictureNumber();
	while (Player.PictureNumber() == Shown)
	{
		REQUIRE(Player.Vblank({}));
		Display.Follow(Player, EMovieFilter::Smooth);
	}
	CHECK(Device.PicturesMade == 3);
	FDisplayFrame After;
	Display.Capture(Screen, Window, After);
	CHECK(std::get<std::shared_ptr<const FDisplayMovie>>(After.Layers.at(0))->Picture == Display.Picture());
	CHECK(Black->Picture == nullptr);

	Display.Reset();
	CHECK(Display.Picture() == nullptr);
}

TEST_CASE("The port's overlays are drawn over the frame only where they have something to show", "[Display][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const FMesResident Resident = Testing::LoadMesResident(*Disc);
	Testing::FFakeDisplayDevice Device;
	FOverlayDisplay Display(Device, "1.0");
	FDisplayFrame Frame;
	FStateNotice Notice;
	Display.AddSpeedMark(EBattleSpeed::Normal, Resident.Font, Frame);
	Display.AddStateNotice(Notice, Resident.Font, Frame);
	Display.AddMessageLog(nullptr, nullptr, Frame);
	CHECK(Frame.Layers.empty());

	Notice.Show("Saved to slot 1.");
	Display.AddSpeedMark(EBattleSpeed::Double, Resident.Font, Frame);
	Display.AddStateNotice(Notice, Resident.Font, Frame);
	const FDisplayList& Mark = ListAt(Frame, 0);
	const FDisplayList& Line = ListAt(Frame, 1);
	CHECK(Mark.Place == EDisplayPlace::SpeedMark);
	CHECK(Mark.Screen == BattleSpeedMarkScreen);
	CHECK(Line.Place == EDisplayPlace::Middle);
	CHECK(Line.Screen == PlayScreen);
	CHECK_FALSE(Mark.Latest.Primitives.empty());
	CHECK_FALSE(Line.Latest.Primitives.empty());
	CHECK_FALSE(Mark.bPrevious);

	// Each draws from pictures of its own, sent before the frame is drawn.
	CHECK(Mark.Vram != Line.Vram);
	int32 Sent = 0;
	for (const auto& Vram : Device.Vrams)
	{
		Sent += Vram->Kept != nullptr ? 1 : 0;
	}
	CHECK(Sent == 2);
}
