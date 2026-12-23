#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "FakeDisplayDevice.h"
#include "Field/FieldRenderOptions.h"
#include "Game/BattleSpeedMark.h"
#include "Menu/MenuButtonIcons.h"
#include "Scene/FieldSceneDraw.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

// What the display's frames are made of, whichever frontend draws them.

namespace
{
	FDrawPrimitive SpriteFrom(uint16 Vram)
	{
		return MakeSprite(0, 0, 8, 8, FDrawTexture{Vram, {}, {}}, 0, 0);
	}
}

TEST_CASE("A layer's screen lies in the picture's middle, the speed mark's in the corner of the frame's rows", "[Display]")
{
	FDisplayList List;
	List.Screen = PlayScreen;
	const FPictureArea Whole{{0, 0, 1920, 1080}, 0};
	CHECK(DisplayListRect(List, Whole, PlayScreen) == Whole.ScreenRect(PlayScreen));

	List.Screen = BattleSpeedMarkScreen;
	List.Place = EDisplayPlace::SpeedMark;
	CHECK(DisplayListRect(List, Whole, PlayScreen) == PlaceBattleSpeedMark(1920, 1080));

	// With whole pixels the mark keeps to the rows the frame's own screen takes, counted from the display's corner.
	const FPictureArea Integer{{164, 92, 1592, 896}, 4};
	FDisplayRect Mark = PlaceBattleSpeedMark(1592, 896);
	Mark.X += 164;
	Mark.Y += 92;
	CHECK(DisplayListRect(List, Integer, PlayScreen) == Mark);
	const FPictureArea Rows = Integer.Rows({320, 216});
	CHECK(Rows.Rect == FDisplayRect{164, 92 + 16, 1592, 864});
	CHECK(Rows.WholeScale == 4);
}

TEST_CASE("A layer's primitives are drawn in stretches that read one VRAM each", "[Display]")
{
	Testing::FFakeDisplayDevice Device;
	FDisplayList List;
	List.Vram = Device.MakeVram();
	List.IconVram = Device.MakeVram();
	FDrawPrimitive Plain = MakeGouraudRect({0, 0, 4, 4}, {});
	List.Latest.Primitives = {SpriteFrom(0), Plain, SpriteFrom(FMenuButtonIcons::PicturesVram), SpriteFrom(FMenuButtonIcons::PicturesVram), SpriteFrom(0)};

	const FDisplayListStretch First = NextDisplayListStretch(List, 0, 5);
	CHECK(First.First == 0);
	CHECK(First.End == 2);
	CHECK(First.Vram == List.Vram.get());
	const FDisplayListStretch Icons = NextDisplayListStretch(List, First.End, 5);
	CHECK(Icons.End == 4);
	CHECK(Icons.Vram == List.IconVram.get());
	const FDisplayListStretch Last = NextDisplayListStretch(List, Icons.End, 5);
	CHECK(Last.End == 5);
	CHECK(Last.Vram == List.Vram.get());
	const FDisplayListStretch None = NextDisplayListStretch(List, Last.End, 5);
	CHECK(None.First == None.End);
	CHECK(None.Vram == nullptr);

	// A part of the list ends where it is asked to; a list with no button pictures reads its own VRAM throughout.
	CHECK(NextDisplayListStretch(List, 2, 3).End == 3);
	List.IconVram = nullptr;
	CHECK(NextDisplayListStretch(List, 0, 5).End == 5);
}

TEST_CASE("What a display frame holds is filled again only once the frame has let go of it", "[Display]")
{
	TDisplayPool<FDisplayList> Pool;
	std::shared_ptr<FDisplayList> Held = Pool.Take();
	Held->Alpha = 0.25f;
	const std::shared_ptr<FDisplayList> Other = Pool.Take();
	CHECK(Other != Held);
	const FDisplayList* const Freed = Held.get();
	Held.reset();
	CHECK(Pool.Take().get() == Freed);
}

TEST_CASE("The field's compass is moved out to where the player has it, but not off the scene nor over the touch controls", "[Display]")
{
	const auto List = std::make_shared<FDisplayList>();
	List->Screen = {320, 224};
	const FPictureArea Area{{0, 0, 2520, 1080}, 0};
	const FDisplayRect Screen = Area.ScreenRect(List->Screen);
	const auto Shift = [&](bool bTouchOverlay = false) { return DisplayListFrame(FDisplayListPart(List), Area, bTouchOverlay).RightShift; };
	CHECK(Shift() == 0);

	List->Compass = FDisplayCompass{ECompassPlacement::Wide, false, false};
	CHECK(Shift() == CompassRightEdge(2520, 1080, ECompassPlacement::Wide) - (Screen.X + Screen.Width));
	CHECK(Shift() > 0);
	CHECK(Shift(true) == 0);
	List->Compass->Placement = ECompassPlacement::Screen;
	CHECK(Shift() == 2520 - (Screen.X + Screen.Width));
	// A scene staged before a painted picture ends at the picture's side, and the compass with it.
	List->Compass->bStaged = true;
	const FDisplayRect Staged = FieldPictureArea(2520, 1080);
	CHECK(Shift() == Staged.X + Staged.Width - (Screen.X + Screen.Width));
	List->Compass->bInPlace = true;
	CHECK(Shift() == 0);

	CHECK_FALSE(DisplayListFrame(FDisplayListPart(List), Area, false).bHideRightAnchored);
	List->Compass->Placement = ECompassPlacement::Off;
	CHECK(DisplayListFrame(FDisplayListPart(List), Area, false).bHideRightAnchored);
}

TEST_CASE("A layer's list is drawn blended with the tick before where it has one, a part of it from its first primitive to its end", "[Display]")
{
	const auto List = std::make_shared<FDisplayList>();
	List->Alpha = 0.25f;
	const FPictureArea Area{{0, 0, 1920, 1080}, 0};
	const FDrawListFrame Alone = DisplayListFrame(FDisplayListPart(List, 2, 5), Area, false);
	CHECK(Alone.Latest == &List->Latest);
	CHECK(Alone.Previous == nullptr);
	CHECK((Alone.First == 2 && Alone.End == 5));
	List->bPrevious = true;
	const FDrawListFrame Blended = DisplayListFrame(FDisplayListPart(List), Area, false);
	CHECK(Blended.Previous == &List->Previous);
	CHECK(Blended.Matches == &List->Matches);
	CHECK(Blended.Alpha == 0.25f);
}
