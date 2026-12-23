#pragma once

#include "Presentation/ScreenLayout.h"

#include <vector>

namespace Weltall
{
	class FTouchPad;

	/** What the touch pad draws over a display frame: each control in the display's pixels, and what of it is held. */
	struct FTouchControlsDraw
	{
		struct FControl
		{
			float X = 0.0f;
			float Y = 0.0f;
			float Radius = 0.0f;
			/** 0 the cross; 1-4 Triangle, Circle, Cross, Square; 5-8 L1, L2, R1, R2; 9 Select; 10 Start; 11 the stick. */
			uint32 Kind = 0;
			/** The cross's directions held (1 up, 2 right, 4 down, 8 left), or 1 for a held button or stick. */
			uint32 Held = 0;
			/** Where the stick's knob is pushed, in its radii from its centre. */
			float KnobX = 0.0f;
			float KnobY = 0.0f;
		};

		/** The stick's knob's own radius, in the stick's. */
		static constexpr float KnobRadius = 0.45f;

		std::vector<FControl> Controls;
		float Opacity = 1.0f;

		bool IsShown() const { return !Controls.empty() && Opacity > 0.0f; }
	};

	/** Pad's controls over a display Height pixels high, as opaque as FControlBindings::TouchOpacity has them. */
	WELTALLCORE_API FTouchControlsDraw DrawTouchPad(const FTouchPad& Pad, int32 Height, int32 Opacity);

	/** The pixels a control is drawn within, on the display or past its edges. */
	WELTALLCORE_API FDisplayRect TouchControlArea(const FTouchControlsDraw::FControl& Control);
}
