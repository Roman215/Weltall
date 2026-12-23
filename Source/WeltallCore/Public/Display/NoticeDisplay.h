#pragma once

#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"

#include <memory>
#include <utility>
#include <vector>

namespace Weltall
{
	class FBootNotice;
	class IDisplayDevice;

	/** The kernel's notice as the display shows it: its draw list each vertical blank, drawn between the last two. */
	class FNoticeDisplay
	{
	public:
		WELTALLCORE_API explicit FNoticeDisplay(IDisplayDevice& Device);

		/** After each of the notice's vertical blanks. */
		WELTALLCORE_API void Follow(const FBootNotice& Notice);

		/** The next notice starts afresh. */
		void Reset() { bFollowed = false; }

		/** Adds the notice to Frame, Alpha of the way from the vertical blank before to the latest; false, nothing added, before the first. */
		WELTALLCORE_API bool Capture(float Alpha, FDisplayFrame& Frame);

	private:
		std::shared_ptr<IDisplayVram> Vram;
		FDrawList Latest;
		FDrawList Previous;
		std::vector<int32> Matches;
		std::vector<std::pair<uint32, int32>> MatchScratch;
		bool bFollowed = false;
		TDisplayPool<FDisplayList> Lists;
	};
}
