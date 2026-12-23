#include "Display/DisplayFrame.h"

#include "Field/FieldRenderOptions.h"
#include "Game/BattleSpeedMark.h"
#include "Menu/MenuButtonIcons.h"
#include "Scene/FieldSceneDraw.h"

#include <algorithm>

namespace Weltall
{
	namespace
	{
		bool DrawsFromIcons(const FDrawPrimitive& Primitive)
		{
			return Primitive.Texture && Primitive.Texture->Vram == FMenuButtonIcons::PicturesVram;
		}
	}

	FDisplayRect DisplayListRect(const FDisplayList& List, const FPictureArea& Area, FScreenSize FrameScreen)
	{
		if (List.Place == EDisplayPlace::SpeedMark)
		{
			const FDisplayRect Rows = Area.Rows(FrameScreen).Rect;
			FDisplayRect Mark = PlaceBattleSpeedMark(Rows.Width, Rows.Height);
			Mark.X += Rows.X;
			Mark.Y += Rows.Y;
			return Mark;
		}
		if (List.Place == EDisplayPlace::Rows)
		{
			return Area.Rows(List.Screen).Rect;
		}
		return Area.ScreenRect(List.Place == EDisplayPlace::FrameScreen ? FrameScreen : List.Screen);
	}

	FDrawListFrame DisplayListFrame(const FDisplayListPart& Part, const FPictureArea& Area, bool bTouchOverlay)
	{
		const FDisplayList& List = *Part.List;
		FDrawListFrame Frame;
		Frame.Latest = &List.Latest;
		Frame.Previous = List.bPrevious ? &List.Previous : nullptr;
		Frame.Matches = List.bPrevious ? &List.Matches : nullptr;
		Frame.Alpha = List.Alpha;
		Frame.First = Part.First;
		Frame.End = Part.End;
		if (List.Compass)
		{
			const FDisplayCompass& Compass = *List.Compass;
			Frame.bHideRightAnchored = Compass.Placement == ECompassPlacement::Off;
			if (!Frame.bHideRightAnchored && !Compass.bInPlace && !bTouchOverlay)
			{
				const FDisplayRect Rows = Area.Rows(List.Screen).Rect;
				const FDisplayRect Staged = FieldPictureArea(Rows.Width, Rows.Height);
				const int32 SceneRight = Compass.bStaged ? Rows.X + Staged.X + Staged.Width : Rows.X + Rows.Width;
				const int32 CompassRight = Area.Rect.X + CompassRightEdge(Area.Rect.Width, Area.Rect.Height, Compass.Placement);
				const FDisplayRect Screen = Area.ScreenRect(List.Screen);
				Frame.RightShift = std::min(CompassRight, SceneRight) - (Screen.X + Screen.Width);
			}
		}
		return Frame;
	}

	FDisplayListStretch NextDisplayListStretch(const FDisplayList& List, std::size_t First, std::size_t End)
	{
		const std::vector<FDrawPrimitive>& Primitives = List.Latest.Primitives;
		const std::size_t Count = std::min(End, Primitives.size());
		if (First >= Count)
		{
			return {Count, Count, nullptr};
		}
		const bool bIcons = List.IconVram && DrawsFromIcons(Primitives[First]);
		std::size_t Last = First + 1;
		while (Last < Count && (List.IconVram && DrawsFromIcons(Primitives[Last])) == bIcons)
		{
			++Last;
		}
		return {First, Last, bIcons ? List.IconVram.get() : List.Vram.get()};
	}
}
