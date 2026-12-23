#include "Display/NoticeDisplay.h"

#include "Display/DisplayDevice.h"
#include "Game/BootNotice.h"

namespace Weltall
{
	FNoticeDisplay::FNoticeDisplay(IDisplayDevice& Device) : Vram(Device.MakeVram())
	{
	}

	void FNoticeDisplay::Follow(const FBootNotice& Notice)
	{
		std::swap(Previous, Latest);
		Notice.DrawList(Latest);
		if (!bFollowed)
		{
			// The first vertical blank has none before it: it is paired with itself.
			Previous = Latest;
			bFollowed = true;
		}
		MatchBlendKeys(Previous, Latest, Matches, MatchScratch);
		Vram->Follow(Notice.Vram());
	}

	bool FNoticeDisplay::Capture(float Alpha, FDisplayFrame& Frame)
	{
		if (!bFollowed)
		{
			return false;
		}
		const std::shared_ptr<FDisplayList> List = Lists.Take();
		List->Screen = FBootNotice::ScreenSize;
		List->Latest.Primitives.assign(Latest.Primitives.begin(), Latest.Primitives.end());
		List->Previous.Primitives.assign(Previous.Primitives.begin(), Previous.Primitives.end());
		List->Matches.assign(Matches.begin(), Matches.end());
		List->bPrevious = true;
		List->Alpha = Alpha;
		List->Vram = Vram;
		Frame.Screen = FBootNotice::ScreenSize;
		Frame.Layers.emplace_back(FDisplayListPart(List));
		return true;
	}
}
