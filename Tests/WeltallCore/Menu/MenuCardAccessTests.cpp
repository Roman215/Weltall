#include "Menu/MenuCardAccess.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <numeric>

using namespace Weltall;

namespace
{
	int32 Total(const FCardAccessTiming& Timing)
	{
		return std::accumulate(Timing.Pieces.begin(), Timing.Pieces.end(), 0);
	}
}

TEST_CASE("The card gauge takes the console's measured time, or spreads the chosen time evenly", "[Menu]")
{
	CHECK(CardAccessTiming(ECardAnimation::Off, true).Pieces.empty());
	CHECK(CardAccessTiming(ECardAnimation::Off, false).Pieces.empty());

	// A load: a piece every 4 vblanks, the last held 25 while the save is read in; 149 from the first to completion.
	const FCardAccessTiming Load = CardAccessTiming(ECardAnimation::Original, true);
	REQUIRE(Load.Pieces.size() == 32);
	CHECK(Load.Before == 0);
	CHECK(Load.Pieces.front() == 4);
	CHECK(Load.Pieces.back() == 25);
	CHECK(Total(Load) == 149);
	// A save: 18 vblanks of the message alone, then a piece every 6 (7 the first, 14 the last); with the message's
	// closing frame, 196 from the first piece to completion.
	const FCardAccessTiming Save = CardAccessTiming(ECardAnimation::Original, false);
	REQUIRE(Save.Pieces.size() == 31);
	CHECK(Save.Before == 18);
	CHECK(Save.Pieces[1] == 6);
	CHECK(Total(Save) + 1 == 196);

	for (const auto& [Animation, Seconds] : {std::pair{ECardAnimation::OneSecond, 1}, std::pair{ECardAnimation::TwoSeconds, 2},
			 std::pair{ECardAnimation::ThreeSeconds, 3}})
	{
		for (const bool bLoading : {false, true})
		{
			const FCardAccessTiming Timing = CardAccessTiming(Animation, bLoading);
			CHECK(Timing.Before == 0);
			CHECK(Timing.Pieces.size() == (bLoading ? 32u : 31u));
			CHECK(Total(Timing) == Seconds * 60);
			const auto [Shortest, Longest] = std::minmax_element(Timing.Pieces.begin(), Timing.Pieces.end());
			CHECK(*Longest - *Shortest <= 1);
		}
	}
}
