#include "Scene/BattleScreenWaveDraw.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

TEST_CASE("The screen wave's frames are the same however often each is drawn", "[Scene]")
{
	FBattleScreenWaveFrames Once;
	FBattleScreenWaveFrames Again;
	for (int32 Frame = 1; Frame <= 6; ++Frame)
	{
		const std::vector<FFloat4> Expected = Once.Take(Frame, 1.0f).Vertices;
		REQUIRE_FALSE(Expected.empty());
		// Between the frames (the first has none before it), then at the frame itself.
		Again.Take(Frame, 0.25f);
		CHECK((Again.Take(Frame, 0.75f).Vertices != Expected) == (Frame > 1));
		CHECK(Again.Take(Frame, 1.0f).Vertices == Expected);
	}
	const std::vector<FFloat4> Third = [] { FBattleScreenWaveFrames Fresh; Fresh.Take(2, 1.0f); return Fresh.Take(3, 1.0f).Vertices; }();
	Again.Restart();
	Again.Take(2, 1.0f);
	CHECK(Again.Take(3, 1.0f).Vertices == Third);
}
