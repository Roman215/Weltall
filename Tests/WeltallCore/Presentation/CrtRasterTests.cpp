#include "Presentation/CrtRaster.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;
using Catch::Approx;

namespace
{
	const FCrtParameters Look = CrtParameters(FCrtLook::Monitor());
}

TEST_CASE("A CRT has a line for each of the screen's rows, and as many as the margins hold", "[Presentation]")
{
	const auto Filled = CrtRaster({{0, 0, 1280, 896}, 0}, 1280, 896, Look, PlayScreen);
	REQUIRE(Filled);
	CHECK(Filled->LineCount == 224);
	CHECK(Filled->SourceLinePitch == 4.0f);
	CHECK(Filled->FirstSourceLineTop == 0.0f);
	CHECK(Filled->LinePitch == 4.0f);
	CHECK(Filled->GlowWidth == 320);

	// 216 rows in a picture of 224: four lines above and four below, the first at its top.
	const auto Fewer = CrtRaster({{0, 0, 1280, 896}, 4}, 1280, 896, Look, {320, 216});
	REQUIRE(Fewer);
	CHECK(Fewer->LineCount == 224);
	CHECK(Fewer->FirstSourceLineTop == 0.0f);

	// A margin of part of a row has a line that reaches past the picture's edge.
	const auto Parts = CrtRaster({{0, 0, 1280, 900}, 4}, 1280, 900, Look, PlayScreen);
	REQUIRE(Parts);
	CHECK(Parts->LineCount == 226);
	CHECK(Parts->FirstSourceLineTop == Approx(-2.0f));
}

TEST_CASE("A CRT's lines spread over a picture shown higher than it was composed", "[Presentation]")
{
	const auto Raster = CrtRaster({{0, 0, 1440, 1008}, 0}, 1440, 1080, Look, PlayScreen);
	REQUIRE(Raster);
	CHECK(Raster->LineCount == 224);
	CHECK(Raster->SourceLinePitch == 4.5f);
	CHECK(Raster->LinePitch == Approx(1080.0f / 224.0f));
	CHECK(Raster->FirstLineTop == 0.0f);
	CHECK(Raster->GlowWidth == 320);
}

TEST_CASE("The mask's triads keep their share of the picture, three pixels at the least", "[Presentation]")
{
	const auto Pitch = [](int32 Height, const FCrtParameters& Shown) { return CrtRaster({{0, 0, Height, Height}, 0}, Height, Height, Shown, PlayScreen)->MaskPitch; };
	CHECK(Pitch(1080, Look) == 3);
	CHECK(Pitch(2160, Look) == 5);
	CHECK(Pitch(2160, CrtParameters(FCrtLook::Television())) == 6);
}

TEST_CASE("A picture without room for a row has no lines", "[Presentation]")
{
	CHECK_FALSE(CrtRaster({}, 0, 0, Look, PlayScreen));
	CHECK_FALSE(CrtRaster({{0, 0, 0, 1080}, 0}, 0, 1080, Look, PlayScreen));
}
