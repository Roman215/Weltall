#include "Presentation/TouchControls.h"

#include "Input/TouchPad.h"

#include <cmath>
#include <span>

namespace Weltall
{
	namespace
	{
		constexpr uint32 StickKind = 11;

		uint32 KindOf(const FTouchControl& Control)
		{
			if (Control.Kind != ETouchControlKind::Button)
			{
				return Control.Kind == ETouchControlKind::Stick ? StickKind : 0;
			}
			switch (Control.Button)
			{
			case EPadButton::Triangle: return 1;
			case EPadButton::Circle: return 2;
			case EPadButton::Cross: return 3;
			case EPadButton::Square: return 4;
			case EPadButton::L1: return 5;
			case EPadButton::L2: return 6;
			case EPadButton::R1: return 7;
			case EPadButton::R2: return 8;
			case EPadButton::Select: return 9;
			default: return 10;
			}
		}

		uint32 DirectionsOf(uint16 Buttons)
		{
			const auto Bit = [Buttons](EPadButton Button, uint32 Direction) { return (Buttons & FPadState::Bit(Button)) != 0 ? Direction : 0; };
			return Bit(EPadButton::Up, 1) | Bit(EPadButton::Right, 2) | Bit(EPadButton::Down, 4) | Bit(EPadButton::Left, 8);
		}
	}

	FTouchControlsDraw DrawTouchPad(const FTouchPad& Pad, int32 Height, int32 Opacity)
	{
		FTouchControlsDraw Draw;
		Draw.Opacity = static_cast<float>(Opacity) / static_cast<float>(HighestTouchOpacity);
		const float Heights = static_cast<float>(Height);
		const std::span<const FTouchControl> Controls = Pad.Controls();
		for (std::size_t Index = 0; Index < Controls.size(); ++Index)
		{
			const FTouchControl& Control = Controls[Index];
			FTouchControlsDraw::FControl Drawn;
			Drawn.X = Control.X * Heights;
			Drawn.Y = Control.Y * Heights;
			Drawn.Radius = Control.Radius * Heights;
			Drawn.Kind = KindOf(Control);
			if (Control.Kind == ETouchControlKind::Stick)
			{
				if (const std::optional<std::array<float, 2>> Push = Pad.StickPush())
				{
					Drawn.KnobX = (*Push)[0];
					Drawn.KnobY = (*Push)[1];
					Drawn.Held = 1;
				}
			}
			else
			{
				const uint16 Held = Pad.HeldOn(Index);
				Drawn.Held = Control.Kind == ETouchControlKind::DirectionPad ? DirectionsOf(Held) : (Held != 0 ? 1u : 0u);
			}
			Draw.Controls.push_back(Drawn);
		}
		return Draw;
	}

	FDisplayRect TouchControlArea(const FTouchControlsDraw::FControl& Control)
	{
		// A pixel past its rim for the edge's smoothing, the stick's past its knob pushed to the rim.
		const float Reach = Control.Radius * (Control.Kind == StickKind ? 1.0f + FTouchControlsDraw::KnobRadius : 1.0f) + 2.0f;
		const int32 Left = static_cast<int32>(std::floor(Control.X - Reach));
		const int32 Top = static_cast<int32>(std::floor(Control.Y - Reach));
		return {Left, Top, static_cast<int32>(std::ceil(Control.X + Reach)) - Left, static_cast<int32>(std::ceil(Control.Y + Reach)) - Top};
	}
}
