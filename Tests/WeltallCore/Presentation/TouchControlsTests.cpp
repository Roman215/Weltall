#include "Input/TouchPad.h"
#include "Presentation/TouchControls.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Weltall;

namespace
{
	constexpr int32 Height = 1000;

	FTouchControlsDraw::FControl Drawn(const FTouchControlsDraw& Draw, uint32 Kind)
	{
		const auto At = std::find_if(Draw.Controls.begin(), Draw.Controls.end(), [Kind](const auto& Control) { return Control.Kind == Kind; });
		REQUIRE(At != Draw.Controls.end());
		return *At;
	}
}

TEST_CASE("The touch pad is drawn in the display's pixels, what the fingers hold lit", "[Presentation]")
{
	FTouchPad Pad = FTouchPad::Standard(2.0f);
	const FTouchControl Cross = Pad.Controls()[3];
	REQUIRE(Cross.Button == EPadButton::Cross);
	Pad.Press(1, Cross.X, Cross.Y);
	const FTouchControl Mover = Pad.Controls().front();
	Pad.Press(2, Mover.X + Mover.Radius * 0.5f, Mover.Y + Mover.Radius * 0.5f);
	const FTouchControlsDraw Draw = DrawTouchPad(Pad, Height, 5);
	CHECK(Draw.IsShown());
	CHECK(Draw.Opacity == 0.5f);
	CHECK(Draw.Controls.size() == Pad.Controls().size());
	CHECK(Drawn(Draw, 3).X == Cross.X * Height);
	CHECK(Drawn(Draw, 3).Y == Cross.Y * Height);
	CHECK(Drawn(Draw, 3).Radius == Cross.Radius * Height);
	CHECK(Drawn(Draw, 3).Held == 1);
	CHECK(Drawn(Draw, 2).Held == 0);
	// Right and down.
	CHECK(Drawn(Draw, 0).Held == 6);
	CHECK_FALSE(FTouchControlsDraw{}.IsShown());
	CHECK_FALSE(DrawTouchPad(FTouchPad{}, Height, 10).IsShown());
}

TEST_CASE("The touch pad's stick shows where it is pushed, no further than its rim", "[Presentation]")
{
	FTouchPad Pad = FTouchPad::Standard(2.0f, ETouchMovement::Stick);
	const FTouchControl Stick = Pad.Controls().front();
	const FTouchControlsDraw::FControl Resting = Drawn(DrawTouchPad(Pad, Height, 10), 11);
	CHECK(Resting.Held == 0);
	CHECK(Resting.KnobX == 0.0f);
	Pad.Press(1, Stick.X, Stick.Y);
	Pad.Move(1, Stick.X - Stick.Radius * 3.0f, Stick.Y);
	const FTouchControlsDraw::FControl Pushed = Drawn(DrawTouchPad(Pad, Height, 10), 11);
	CHECK(Pushed.Held == 1);
	CHECK(Pushed.KnobX == -1.0f);
	CHECK(Pushed.KnobY == 0.0f);
	// Its square holds the knob at the rim, a button's its rim.
	const FDisplayRect Area = TouchControlArea(Pushed);
	CHECK(static_cast<float>(Area.X) <= Pushed.X - Pushed.Radius * (1.0f + FTouchControlsDraw::KnobRadius));
	CHECK(static_cast<float>(Area.X + Area.Width) >= Pushed.X + Pushed.Radius * (1.0f + FTouchControlsDraw::KnobRadius));
	CHECK(TouchControlArea({100.0f, 50.0f, 10.0f, 3, 0, 0.0f, 0.0f}) == FDisplayRect{88, 38, 24, 24});
}
