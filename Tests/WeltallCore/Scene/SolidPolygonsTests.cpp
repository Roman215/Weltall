#include "Graphics/TexelKinds.h"
#include "Graphics/Vram.h"
#include "Scene/FieldSceneDraw.h"
#include "Scene/ScenePasses.h"
#include "Scene/WorldMapFrameDraw.h"
#include "SceneTestFrame.h"
#include "WorldMap/WorldMapFrame.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Weltall;

namespace
{
	constexpr uint16 Red = 0x001F;
	constexpr uint16 Blended = 0x8000;
	constexpr FClutPosition Clut{0, 256};

	/** A 4-bit page of transparent texels but for its first 16 x 16, all of index 1, and its CLUT: transparent, red, blended red. */
	FVram MakeVram()
	{
		FVram Vram;
		Vram.Upload({{0, 0, 4, 16}, std::vector<uint16>(64, 0x1111)});
		Vram.Upload({{0, 256, 3, 1}, {0, Red, Red | Blended}});
		return Vram;
	}

	/** The corners of a stretch of the order that are marked as solid polygons', in their numbers, and those that are not. */
	struct FCorners
	{
		std::vector<uint32> Solid;
		std::vector<uint32> Others;
	};

	FCorners CornersOf(const FFieldSceneDraw& Draw, const FFieldDrawRun& Run)
	{
		FCorners Found;
		for (uint32 Place = Run.FirstVertex; Place < Run.FirstVertex + Run.VertexCount; ++Place)
		{
			const uint32 Corner = Draw.Order[Place];
			(Corner & FFieldSceneDraw::SolidCorner ? Found.Solid : Found.Others).push_back(Corner & ~FFieldSceneDraw::SolidCorner);
		}
		return Found;
	}

	/** Pictures of the kinds of texel given that stand for every texel. */
	struct FPictures final : IReplacedTexels
	{
		explicit FPictures(uint8 InKinds) : Kinds(InKinds) {}
		uint64 Set() const override { return Kinds; }
		uint8 KindsWithin(uint32, const FTexelRect&, bool, uint8) const override { return Kinds; }

		const uint8 Kinds;
	};

	std::ptrdiff_t WholeRuns(const FFieldSceneDraw& Draw)
	{
		return std::ranges::count_if(Draw.Runs, &FFieldDrawRun::bWhole);
	}
}

TEST_CASE("Of a field's scenery the polygons without a hole are marked, and their depth is drawn first and by itself", "[Scene]")
{
	// Three quads: the second one's texels are the transparent ones beside the others'.
	Testing::FSceneTestFrame Test;
	Test.AddQuad(-200, -100, -100, 100);
	Test.AddQuad(-100, -100, 0, 100);
	Test.AddQuad(0, -100, 100, 100);
	Test.Scene.Models[0].Parts[0].Primitives[1].Uvs = {FMdlUv{8, 0}, FMdlUv{23, 0}, FMdlUv{8, 15}, FMdlUv{23, 15}};
	for (FFieldScenePolygon& Polygon : Test.Scene.Polygons) Polygon.Clut = Clut;
	Test.Evaluate();
	const FFieldSceneMesh Mesh(Test.Scene);
	FVram Vram = MakeVram();
	FFieldRenderOptions Options;
	Options.Sorting = EFieldSorting::DepthBufferWithScenery;
	FFieldSceneDraw Draw;
	FTexelKindCache Kinds;
	const auto Build = [&](const IReplacedTexels* Pictures = nullptr)
	{
		Kinds.Follow(Vram, Pictures);
		BuildFieldFrameDraw(Test.Scene, Test.Frame, nullptr, 1.0f, Mesh, Options, Draw, &Kinds);
	};
	Build();
	REQUIRE(Draw.Runs.size() == 3);
	CHECK((Draw.Runs[0].bWhole && Draw.Runs[0].Depth == EFieldRunDepth::Mask && Draw.Runs[0].VertexCount == 12));
	CHECK((!Draw.Runs[1].bWhole && Draw.Runs[1].Depth == EFieldRunDepth::Mask && Draw.Runs[1].VertexCount == 6));
	CHECK((!Draw.Runs[2].bWhole && Draw.Runs[2].Depth == EFieldRunDepth::Masked && Draw.Runs[2].VertexCount == 18));
	CHECK(CornersOf(Draw, Draw.Runs[0]).Others.empty());
	CHECK(CornersOf(Draw, Draw.Runs[1]).Solid.empty());
	// The drawing itself keeps the order it had.
	const FCorners Drawn = CornersOf(Draw, Draw.Runs[2]);
	CHECK((Drawn.Solid.size() == 12 && Drawn.Others == CornersOf(Draw, Draw.Runs[1]).Others));
	CHECK(Drawn.Solid == CornersOf(Draw, Draw.Runs[0]).Solid);
	const std::vector<FSceneRunDraw> Draws = SceneRunDraws(Draw, 0, 3);
	CHECK((Draws.front().bWhole && Draws.front().Blend == ESceneBlend::None && !Draws.back().bWhole));

	// Where a pack's pictures stand for the texels, their holes count instead.
	const FPictures Holed(TexelKinds::Plain | TexelKinds::Transparent);
	Build(&Holed);
	CHECK((WholeRuns(Draw) == 0 && CornersOf(Draw, Draw.Runs.back()).Solid.empty()));
	const FPictures Filled(TexelKinds::Plain);
	Build(&Filled);
	REQUIRE(Draw.Runs.size() == 2);
	CHECK((Draw.Runs[0].bWhole && Draw.Runs[0].VertexCount == 18));

	// A hole made in the first quad's texels, and then a palette whose first colour is no hole any more.
	Vram.Upload({{0, 5, 1, 1}, {0x1110}});
	Build();
	CHECK((WholeRuns(Draw) == 0 && CornersOf(Draw, Draw.Runs.back()).Solid.empty()));
	Vram.Upload({{0, 256, 1, 1}, {Red}});
	Build();
	REQUIRE(Draw.Runs.size() == 2);
	CHECK((Draw.Runs[0].bWhole && Draw.Runs[0].VertexCount == 18));

	// Without the VRAM nothing is known.
	BuildFieldFrameDraw(Test.Scene, Test.Frame, nullptr, 1.0f, Mesh, Options, Draw);
	CHECK((WholeRuns(Draw) == 0 && CornersOf(Draw, Draw.Runs.back()).Solid.empty()));
}

TEST_CASE("Of the world map's polygons only those one pass draws every texel of are solid", "[Scene]")
{
	FVram Vram = MakeVram();
	// Beside the first texels of index 1, eight of index 2 (blended).
	Vram.Upload({{4, 0, 2, 16}, std::vector<uint16>(32, 0x2222)});
	FWorldMapFrame Frame;
	Frame.ProjectionDistance = 256;
	const auto Quad = [&Frame](uint8 FirstU, uint8 LastU, bool bSemiTransparent, EWorldMapLayer Layer)
	{
		FWorldMapPolygon& Polygon = Frame.Polygons.emplace_back();
		Polygon.CornerCount = 4;
		Polygon.View = {{{-10, -10, 500}, {10, -10, 500}, {-10, 10, 500}, {10, 10, 500}}};
		Polygon.Layer = Layer;
		Polygon.bTextured = true;
		Polygon.bSemiTransparent = bSemiTransparent;
		Polygon.Clut = 256 << 6;
		Polygon.TexelMin = {FirstU, 0};
		Polygon.TexelMax = {LastU, 15};
	};
	Quad(0, 15, false, EWorldMapLayer::Terrain);  // plain
	Quad(8, 23, false, EWorldMapLayer::Terrain);  // plain and blended, drawn opaque
	Quad(8, 23, true, EWorldMapLayer::Terrain);	  // plain and blended, each in a pass of its own
	Quad(16, 23, true, EWorldMapLayer::Terrain);  // blended
	Quad(16, 31, false, EWorldMapLayer::Terrain); // with holes
	FWorldMapRenderOptions Options;
	Options.Sorting = EFieldSorting::DepthBufferWithScenery;
	FTexelKindCache Kinds;
	Kinds.Follow(Vram);
	FFieldSceneDraw Draw;
	BuildWorldMapFrameDraw(Frame, nullptr, Options, Draw, 216.0f, 1.0f, nullptr, &Kinds);
	std::array<int32, 5> Solid{};
	for (const uint32 Corner : Draw.Order)
	{
		const uint32 Polygon = Draw.DynamicCorners[Corner & ~FFieldSceneDraw::SolidCorner].Polygon;
		const int32 Marked = (Corner & FFieldSceneDraw::SolidCorner) != 0 ? 1 : -1;
		CHECK((Solid[Polygon] == 0 || Solid[Polygon] == Marked));
		Solid[Polygon] = Marked;
	}
	CHECK(Solid == std::array<int32, 5>{1, 1, -1, 1, -1});
	REQUIRE(WholeRuns(Draw) == 1);
	CHECK((Draw.Runs[0].bWhole && Draw.Runs[0].VertexCount == 12));
}
