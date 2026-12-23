#include "Scene/BattleTransitionDraw.h"
#include "Scene/FieldPictureDraw.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

// The pictures of earlier frames drawn over a target: whole, and in a battle's transition's triangles.

namespace
{
	/** The target's pixel a vertex is drawn at. */
	FFloat2 Drawn(const FFieldPictureDraw& Draw, const FFloat4& Vertex)
	{
		return {Vertex.X * Draw.Placement.X + Draw.Placement.Z, Vertex.Y * Draw.Placement.Y + Draw.Placement.W};
	}

	/** The picture's UV a vertex shows. */
	FFloat2 Shown(const FFieldPictureDraw& Draw, const FFloat4& Vertex)
	{
		return {Vertex.Z * Draw.SourcePlacement.X + Draw.SourcePlacement.Z, Vertex.W * Draw.SourcePlacement.Y + Draw.SourcePlacement.W};
	}

	bool Near(const FFloat2& Is, float X, float Y)
	{
		return std::abs(Is.X - X) < 0.001f && std::abs(Is.Y - Y) < 0.001f;
	}
}

TEST_CASE("A picture drawn over its area again keeps to it, scaled about its middle", "[Scene]")
{
	const FDisplayRect Area{100, 50, 640, 360};
	const FFieldPictureDraw Whole = PictureOver(Area, 1.0f);
	REQUIRE(Whole.Vertices.size() == 6);
	CHECK(Near(Drawn(Whole, Whole.Vertices[0]), 100.0f, 50.0f));
	CHECK(Near(Shown(Whole, Whole.Vertices[0]), 0.0f, 0.0f));
	CHECK(Near(Drawn(Whole, Whole.Vertices[4]), 740.0f, 410.0f));
	CHECK(Near(Shown(Whole, Whole.Vertices[4]), 1.0f, 1.0f));
	CHECK((Whole.bScissor && Whole.Scissor == Area));

	const FFieldPictureDraw Grown = PictureOver(Area, 1.5f);
	CHECK(Near(Drawn(Grown, Grown.Vertices[0]), 420.0f - 480.0f, 230.0f - 270.0f));
	CHECK(Near(Drawn(Grown, Grown.Vertices[4]), 420.0f + 480.0f, 230.0f + 270.0f));
	CHECK(Grown.Scissor == Area);
}

TEST_CASE("A battle's transition draws its triangles over the picture's area, each from the picture's own place", "[Scene]")
{
	FBattleTransitionDraw Shards;
	// A triangle where the picture has it, on the 320 x 224 screen, and one moved off it.
	Shards.Vertices = {{160.0f, 112.0f, 160.0f, 112.0f}, {160.0f, 0.0f, 160.0f, 0.0f}, {320.0f, 112.0f, 160.0f, 112.0f}};
	Shards.Shades = {1.0f, 0.5f, 2.0f};
	Shards.Blend = EFieldPictureBlend::Average;
	const FDisplayRect Area{40, 20, 1920, 1080};
	const FFieldPictureDraw Draw = BattleTransitionTriangles(Shards, Area);
	CHECK(Draw.Vertices.data() == Shards.Vertices.data());
	CHECK(Draw.Shades.data() == Shards.Shades.data());
	CHECK(Draw.Blend == EFieldPictureBlend::Average);
	CHECK((Draw.bScissor && Draw.Scissor == Area));

	// The screen's middle is the area's, and its top the area's; the pixels are square.
	CHECK(Near(Drawn(Draw, Shards.Vertices[0]), 40.0f + 960.0f, 20.0f + 540.0f));
	CHECK(Near(Drawn(Draw, Shards.Vertices[1]), 40.0f + 960.0f, 20.0f));
	CHECK(Near(Drawn(Draw, Shards.Vertices[2]), 40.0f + 960.0f + 160.0f * 1080.0f / 224.0f, 20.0f + 540.0f));
	// Unmoved, a vertex shows the picture's pixel it lies on; the picture is the area's size.
	CHECK(Near(Shown(Draw, Shards.Vertices[0]), 0.5f, 0.5f));
	CHECK(Near(Shown(Draw, Shards.Vertices[1]), 0.5f, 0.0f));
	CHECK(Near(Shown(Draw, Shards.Vertices[2]), 0.5f, 0.5f));
}
