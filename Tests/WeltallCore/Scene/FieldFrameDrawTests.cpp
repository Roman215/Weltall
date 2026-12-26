#include "FakeScenePictures.h"
#include "Graphics/Vram.h"
#include "Scene/FieldSceneDraw.h"
#include "Scene/FieldSurfaces.h"
#include "SceneTestFrame.h"

#include <catch_amalgamated.hpp>

#include <cstdio>

using namespace Weltall;

namespace
{
	/** A corner of the drawing as it lies in the view. */
	FFloat3 Seen(const FFieldSceneDraw& Draw, std::size_t Index)
	{
		const FFieldSceneCorner& Corner = Draw.DynamicCorners[Index];
		float Place[3] = {};
		for (std::size_t Axis = 0; Axis < 3; ++Axis)
		{
			const FFloat4& Row = Draw.Objects[3 * Corner.Object + Axis];
			Place[Axis] = Dot({Row.X, Row.Y, Row.Z}, Corner.Position) + Row.W;
		}
		return {Place[0], Place[1], Place[2]};
	}

	/** A pack's picture of 8 x 8 of the sprite's pixels from its place on, read. */
	FSpriteFrameLookup WholeFrame()
	{
		FSpriteFrameLookup Found;
		Found.Image = std::make_shared<FTextureModImage>();
		Found.Width = 8;
		Found.Height = 8;
		Found.Corners = {{{0, 0}, {64, 0}, {0, 64}, {64, 64}}};
		Found.View = FDrawnPicture::FirstView + 7;
		return Found;
	}
}

TEST_CASE("A field's drawing moved to another view shows each point where that view sees it", "[Scene]")
{
	// From turns the world a quarter about the vertical and scales it by 3; To only moves it.
	FGteMatrix From;
	From.M = {{{0, 0, 3 * FGteMatrix::One}, {0, 3 * FGteMatrix::One, 0}, {-3 * FGteMatrix::One, 0, 0}}};
	From.T = {10, -20, 1500};
	FGteMatrix To = FGteMatrix::Identity();
	To.T = {-40, 5, 900};
	const FGteVector World{100, 50, -30};
	FFieldSceneDraw Draw;
	Draw.Objects = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
	Draw.DynamicCorners.emplace_back().Position = FFloat3(ViewPoint(From, World));
	MoveFieldSceneView(Draw, FAffine::From(From), FAffine::From(To));
	CHECK((Seen(Draw, 0) - FFloat3(ViewPoint(To, World))).Length() < 0.01f);
}

TEST_CASE("A pack's whole picture of a sprite's frame takes the place of its parts", "[Scene]")
{
	Testing::FSceneTestFrame Test;
	Test.AddSprite(-40, -20);
	Test.AddPart(0);
	Test.AddPart(32);
	Test.Evaluate();
	const FFieldSceneMesh Mesh(Test.Scene);
	const FVram Vram;
	FFieldSceneDraw Draw;
	Testing::FFakeScenePictures Packs;
	const auto Build = [&]() { BuildFieldFrameDraw(Test.Scene, Test.Frame, nullptr, 1.0f, Mesh, {}, Draw, nullptr, &Packs, &Vram); };

	Build();
	CHECK(Packs.FramesAsked == 0);
	REQUIRE(Draw.DynamicPolygons.size() == 2);
	CHECK((Draw.Pictures.empty() && Draw.SpriteCells.size() == 2));
	const FFloat3 Place = Seen(Draw, 0);
	const uint32 PartsPage = Draw.DynamicPolygons[0].Texture;

	// Only being read now, it arrives while the frame waits for it: the first part draws all of it, the other nothing.
	Packs.SpriteFrame = WholeFrame();
	Build();
	CHECK(Packs.PartsAsked == 2);
	REQUIRE(Draw.Pictures.size() == 1);
	CHECK(Draw.Pictures[0].Region.View == WholeFrame().View);
	CHECK(Draw.DynamicPolygons[0].Texture == WholeFrame().View);
	CHECK(Draw.DynamicPolygons[0].TexelMax == (7u | 7u << 8));
	CHECK(Draw.DynamicPolygons[1].Texture == NoTextureView);
	CHECK(Draw.SpriteCells.empty());
	CHECK(Seen(Draw, 0) == Place);
	CHECK(Seen(Draw, 1) - Place == FFloat3(64, 0, 0));
	CHECK(Seen(Draw, 2) - Place == FFloat3(0, 64, 0));
	CHECK((Draw.DynamicCorners[1].TexCoord == FFloat2(8, 0) && Draw.DynamicCorners[2].TexCoord == FFloat2(0, 8)));
	CHECK((Seen(Draw, 6) == Seen(Draw, 7) && Seen(Draw, 6) == Seen(Draw, 8)));

	// One that takes longer leaves the parts as they are.
	Packs.bRead = false;
	Packs.bReadsInTime = false;
	Build();
	CHECK((Draw.Pictures.empty() && Draw.DynamicPolygons[0].Texture == PartsPage && Draw.SpriteCells.size() == 2));

	// A sprite only some of whose parts blend keeps its parts; one that blends all over does not.
	Packs.bRead = true;
	Packs.FramesAsked = 0;
	Test.Frame.Quads[1].Quad.ColorCode |= 1u << 25;
	Build();
	CHECK((Draw.Pictures.empty() && Packs.FramesAsked == 0));
	Test.Frame.Quads[0].Quad.ColorCode |= 1u << 25;
	Build();
	CHECK((Draw.Pictures.size() == 1 && Packs.FramesAsked == 1));
	Test.Frame.Quads[0].Quad.ColorCode &= ~(1u << 25);
	Test.Frame.Quads[1].Quad.ColorCode &= ~(1u << 25);

	// Too far apart for one picture, each part takes its piece, the one that shows its texels turned across as well.
	Packs.SpriteFrame->Cuts = {{{{0, 0}, {4, 0}, {0, 8}, {4, 8}}}, {{{8, 1}, {4, 1}, {8, 9}, {4, 9}}}};
	Build();
	REQUIRE(Draw.Pictures.size() == 1);
	CHECK(Draw.DynamicPolygons[0].TexelMax == (3u | 7u << 8));
	CHECK((Draw.DynamicPolygons[1].TexelMin == (4u | 1u << 8) && Draw.DynamicPolygons[1].TexelMax == (7u | 7u << 8)));
	CHECK((Draw.DynamicCorners[6].TexCoord == FFloat2(8, 1) && Draw.DynamicCorners[7].TexCoord == FFloat2(4, 1)));
	CHECK(Draw.SpriteCells.empty());
	CHECK(Seen(Draw, 0) == Place);
}

TEST_CASE("A wading sprite's picture is cut at its line", "[Scene]")
{
	Testing::FSceneTestFrame Test;
	Test.AddSprite(-40, -20);
	Test.AddPart(0);
	Test.Evaluate();
	const FFieldSceneMesh Mesh(Test.Scene);
	const FVram Vram;
	FFieldSceneDraw Draw;
	Testing::FFakeScenePictures Packs;
	Packs.SpriteFrame = WholeFrame();
	Packs.bRead = true;
	const auto Build = [&]() { BuildFieldFrameDraw(Test.Scene, Test.Frame, nullptr, 1.0f, Mesh, {}, Draw, nullptr, &Packs, &Vram); };
	Build();
	const FFloat3 Place = Seen(Draw, 0);

	// A piece of the part shows the picture down to the line, or from there on.
	const FSpriteQuad Whole = Test.Frame.Quads[0].Quad;
	Test.Frame.UncutParts = {Whole, Whole};
	FFieldCharacterView& View = Test.Frame.Characters[0];
	View.ClipLine = 16;
	View.UncutCount = 2;
	for (const bool bAbove : {true, false})
	{
		View.Clip = bAbove ? ESpriteClip::KeepAbove : ESpriteClip::KeepBelow;
		Test.Frame.Quads[0].Quad.V1 = static_cast<int16>(Whole.V1 - 1);
		Build();
		CHECK(Packs.PartsAsked == 2);
		REQUIRE(Draw.Pictures.size() == 1);
		CHECK(Seen(Draw, 0) - Place == FFloat3(0, bAbove ? 0.0f : 16.0f, 0));
		CHECK(Seen(Draw, 2) - Place == FFloat3(0, bAbove ? 16.0f : 64.0f, 0));
		CHECK(Draw.DynamicCorners[0].TexCoord == FFloat2(0, bAbove ? 0.0f : 2.0f));
		CHECK(Draw.DynamicCorners[2].TexCoord == FFloat2(0, bAbove ? 2.0f : 8.0f));
	}
	// Pieces of what is not known are left as they are.
	View.UncutCount = 0;
	Build();
	CHECK(Draw.Pictures.empty());
}

TEST_CASE("A field's scenery is drawn from a pack's pictures of its surfaces once they are read", "[Scene]")
{
	Testing::FSceneTestFrame Test;
	Test.AddQuad(-200, -100, 0, 100);
	Test.AddQuad(0, -100, 200, 100);
	Test.AddQuad(0, 100, 200, 200);
	Test.Evaluate();
	const FVram Vram;
	Testing::FFakeScenePictures Packs;
	FFieldSurfaces Surfaces;
	double Now = 0.0;
	const auto Follow = [&](bool bNewScene) { return Surfaces.Follow(&Packs, Test.Scene, bNewScene, Vram, Now += 1.0); };
	CHECK_FALSE(Follow(true));

	// A picture of the first two quads.
	char Index[128];
	std::snprintf(Index, sizeof(Index), "%016llx -1 0 floor.bc7 0 1 -200 -100 0.5 200 100 0,1\n",
		static_cast<unsigned long long>(FieldSurfacePart(Test.Scene.Models[0].Parts[0]).Shape));
	REQUIRE(Packs.SurfaceList.Add(Index));
	Packs.PacksGeneration = 2;
	CHECK_FALSE(Follow(false));
	CHECK(Surfaces.Polygons().empty());
	Packs.bRead = true;
	CHECK(Follow(false));
	CHECK_FALSE(Follow(false));
	REQUIRE((Surfaces.Polygons().size() == 2 && Surfaces.Pictures().size() == 1));

	FFieldSceneMesh Mesh(Test.Scene);
	const uint32 TilesPage = Mesh.States()[0].Texture;
	Mesh.DrawSurfaces(Test.Scene, Surfaces);
	CHECK(Mesh.Pictures().size() == 1);
	CHECK((Mesh.States()[0].Texture >= FDrawnPicture::FirstSurfaceView && Mesh.States()[1].Texture == Mesh.States()[0].Texture));
	CHECK(Mesh.States()[2].Texture == TilesPage);

	// Too large for what the GPU has room for, or packs that have none of this scene: the tiles again.
	Packs.SurfacePixels = 200 * 100 - 1;
	Packs.PacksGeneration = 3;
	CHECK(Follow(false));
	CHECK((Surfaces.Polygons().empty() && !Follow(false)));
	Packs.SurfacePixels = 200 * 100;
	Packs.PacksGeneration = 4;
	CHECK(Follow(false));
	Packs.SurfaceList = {};
	REQUIRE(Packs.SurfaceList.Add("1 -1 0 other.bc7 0 1 0 0 1 8 8 0\n"));
	Packs.PacksGeneration = 5;
	CHECK(Follow(false));
	CHECK((Surfaces.Polygons().empty() && !Follow(false)));

	// Other packs' pictures of it take the place of the first ones' once they are read, or after a moment the tiles do.
	Packs.SurfaceList = {};
	REQUIRE(Packs.SurfaceList.Add(Index));
	Packs.PacksGeneration = 6;
	CHECK(Follow(false));
	Packs.bRead = false;
	Packs.PacksGeneration = 7;
	CHECK_FALSE(Follow(false));
	CHECK(Follow(false));
	CHECK(Surfaces.Polygons().empty());
	Packs.bRead = true;
	CHECK((Follow(false) && Surfaces.Polygons().size() == 2));
	Packs.SurfaceList = {};
	CHECK(Follow(false));
	CHECK((Surfaces.Polygons().empty() && !Follow(false)));

	// The packs put away: the tiles at once, and nothing more to follow.
	REQUIRE(Packs.SurfaceList.Add(Index));
	Packs.PacksGeneration = 8;
	REQUIRE((Follow(false) && Surfaces.Polygons().size() == 2));
	CHECK(Surfaces.Follow(nullptr, Test.Scene, false, Vram, Now += 1.0));
	CHECK(Surfaces.Polygons().empty());
	CHECK_FALSE(Surfaces.Follow(nullptr, Test.Scene, false, Vram, Now += 1.0));
	CHECK_FALSE(Surfaces.Follow(nullptr, Test.Scene, true, Vram, Now += 1.0));
}
