#include "Scene/FieldSceneDraw.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

TEST_CASE("A painted picture is stretched across a wide target as far as 21:9", "[Scene]")
{
	// The original's screen fills a target 10:7 wide; a wider one stretches the picture as far as 21:9 and cuts it there.
	CHECK(FieldPictureStretchFactor(1440, 1008) == 1.0f);
	CHECK(FieldPictureStretchFactor(1440, 1080) == 1.0f);
	CHECK(FieldPictureStretchFactor(1920, 1080) == Catch::Approx((16.0f / 9.0f) / (10.0f / 7.0f)));
	CHECK(FieldPictureStretchFactor(2520, 1080) == Catch::Approx((21.0f / 9.0f) / (10.0f / 7.0f)));
	CHECK(FieldPictureStretchFactor(3840, 1080) == FieldPictureStretchFactor(2520, 1080));
	CHECK(FieldPictureArea(1920, 1080) == FDisplayRect{0, 0, 1920, 1080});
	CHECK(FieldPictureArea(3840, 1080) == FDisplayRect{660, 0, 2520, 1080});
}

TEST_CASE("A stretched picture carries the scene before it sideways, each thing keeping its shape", "[Scene]")
{
	// Object 0 the picture, 1 a model, 2 the identity the view-space corners are drawn by, 3 a view turned a quarter about y.
	FFieldSceneDraw Draw;
	Draw.Objects = {{1, 0, 0, 10}, {0, 1, 0, 0}, {0, 0, 1, 500}, {1, 0, 0, 100}, {0, 1, 0, 0}, {0, 0, 1, 500}, {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0},
		{0, 0, 1, 5}, {0, 1, 0, 0}, {-1, 0, 0, 300}};
	const auto AddCorner = [&Draw](const FFloat3& Position, uint32 Object, const FFloat3& Anchor, bool bMoves)
	{
		FFieldSceneCorner& Corner = Draw.DynamicCorners.emplace_back();
		Corner.Position = Position;
		Corner.Object = Object;
		Draw.PictureStretch.CornerAnchors.push_back(Anchor);
		Draw.PictureStretch.CornerMoves.push_back(bMoves ? 1 : 0);
	};
	AddCorner({50, 0, 400}, 2, {40, 0, 400}, true);
	AddCorner({50, 0, 400}, 1, {}, false);
	AddCorner({10, 0, 20}, 3, {10, 0, 20}, true);
	FFieldPictureStretch& Stretch = Draw.PictureStretch;
	Stretch.Pictures = {0};
	Stretch.ObjectAnchors = {FFieldPictureStretch::NoAnchor, 1, FFieldPictureStretch::NoAnchor, FFieldPictureStretch::NoAnchor};

	std::vector<FFloat4> Objects;
	std::vector<FFieldSceneCorner> Corners;
	CHECK_FALSE(StretchFieldPictureScene(Draw, 1.5f, Objects, Corners));
	Stretch.bStaged = true;
	CHECK_FALSE(StretchFieldPictureScene(Draw, 1.0f, Objects, Corners));
	REQUIRE(StretchFieldPictureScene(Draw, 1.5f, Objects, Corners));
	// The picture's points half as far across again, its depth as it was; the model moved by half its place across.
	CHECK(Objects[0] == FFloat4(1.5f, 0, 0, 15));
	CHECK(Objects[2] == Draw.Objects[2]);
	CHECK(Objects[3] == FFloat4(1, 0, 0, 150));
	CHECK(Objects[6] == Draw.Objects[6]);
	// A view-space corner by half its anchor's place across; a corner of the model with the model's rows.
	CHECK(Corners[0].Position == FFloat3(70, 0, 400));
	CHECK(Corners[1].Position == FFloat3(50, 0, 400));
	// Under the turned view the corner's place across is 20 + 5: it moves 12.5 across the view, along that view's first row.
	CHECK(Corners[2].Position == FFloat3(10, 0, 32.5f));
}
