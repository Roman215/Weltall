#include "Field/FieldScrolls.h"
#include "Scene/ScenePasses.h"

#include <catch_amalgamated.hpp>

#include <map>
#include <set>
#include <utility>

using namespace Weltall;

// What every frontend's GPU is asked for to draw a scene.

namespace
{
	FFieldDrawRun RunOf(EFieldRunDepth Depth, EFieldDepthRule Rule = EFieldDepthRule::Entry, EFieldPass Pass = EFieldPass::Opaque)
	{
		FFieldDrawRun Run;
		Run.FirstVertex = 6;
		Run.VertexCount = 12;
		Run.Pass = static_cast<uint8>(Pass);
		Run.Depth = Depth;
		Run.Rule = Rule;
		return Run;
	}

	/** The draws of one run against the depth buffer. */
	std::vector<FSceneRunDraw> SortedDraws(const FFieldDrawRun& Run, bool bFloors = false)
	{
		FFieldSceneDraw Draw;
		Draw.bDepthBuffer = true;
		Draw.FloorUp = bFloors ? FFloat3(0.0f, -1.0f, 0.0f) : FFloat3();
		Draw.Runs = {Run};
		return SceneRunDraws(Draw, 0, 1);
	}
}

TEST_CASE("In the painter's order each run is one draw that knows no depth, blended as the GPU blends", "[Scene]")
{
	struct FCase
	{
		EFieldPass Pass;
		EBlendMode Mode;
		ESceneBlend Blend;
		float ColorScale;
		float OutputAlpha;
	};
	const FCase Cases[] = {{EFieldPass::Opaque, EBlendMode::Average, ESceneBlend::Opaque, 1.0f, 1.0f},
		{EFieldPass::PlainTexels, EBlendMode::AddQuarter, ESceneBlend::Opaque, 1.0f, 1.0f},
		{EFieldPass::SemiTransparentTexels, EBlendMode::Average, ESceneBlend::Average, 1.0f, 0.5f},
		{EFieldPass::BlendAll, EBlendMode::Add, ESceneBlend::Add, 1.0f, 1.0f},
		{EFieldPass::BlendAll, EBlendMode::Subtract, ESceneBlend::Subtract, 1.0f, 1.0f},
		{EFieldPass::SemiTransparentTexels, EBlendMode::AddQuarter, ESceneBlend::Add, 0.25f, 1.0f}};
	FFieldSceneDraw Draw;
	for (const FCase& Case : Cases)
	{
		Draw.Runs.push_back(RunOf(EFieldRunDepth::None, EFieldDepthRule::Entry, Case.Pass));
		Draw.Runs.back().Blend = Case.Mode;
	}
	const std::vector<FSceneRunDraw> Draws = SceneRunDraws(Draw, 0, static_cast<int32>(Draw.Runs.size()));
	REQUIRE(Draws.size() == std::size(Cases));
	for (std::size_t Index = 0; Index < Draws.size(); ++Index)
	{
		INFO("run " << Index);
		CHECK((Draws[Index].FirstVertex == 6 && Draws[Index].VertexCount == 12));
		CHECK(Draws[Index].Pass == static_cast<uint8>(Cases[Index].Pass));
		CHECK(Draws[Index].Blend == Cases[Index].Blend);
		CHECK(Draws[Index].ColorScale == Cases[Index].ColorScale);
		CHECK(Draws[Index].OutputAlpha == Cases[Index].OutputAlpha);
		CHECK(Draws[Index].Depth == FSceneDepthState());
		CHECK_FALSE(Draws[Index].Depth.IsWriting());
	}
	CHECK(SceneRunDraws(Draw, 2, 5).size() == 3);
	CHECK(SceneRunDraws(Draw, 2, 2).empty());
}

TEST_CASE("A sprite marks its pixels, draws inside the marks and sets its depth back behind it", "[Scene]")
{
	const std::vector<FSceneRunDraw> Mask = SortedDraws(RunOf(EFieldRunDepth::Mask));
	const std::vector<FSceneRunDraw> Inside = SortedDraws(RunOf(EFieldRunDepth::InsideMask));
	const std::vector<FSceneRunDraw> Back = SortedDraws(RunOf(EFieldRunDepth::PushedBack));
	REQUIRE((Mask.size() == 1 && Inside.size() == 1 && Back.size() == 1));
	// The marks: no colour, its depth kept where it is the nearest, a bit of the stencil set there.
	CHECK(Mask[0].Blend == ESceneBlend::None);
	CHECK((Mask[0].Depth.Depth == ESceneCompare::GreaterEqual && Mask[0].Depth.bDepthWrite));
	CHECK((Mask[0].Depth.Stencil == ESceneCompare::Always && Mask[0].Depth.Drawn == ESceneStencil::Replace));
	CHECK((Mask[0].StencilReference != 0 && Mask[0].StencilReference == Mask[0].Depth.StencilWrites));
	// Inside them, a little nearer than the marks, noting with another bit where it drew.
	CHECK(Inside[0].Blend == ESceneBlend::Opaque);
	CHECK((Inside[0].Depth.Stencil == ESceneCompare::NotEqual && !Inside[0].Depth.bDepthWrite));
	CHECK((Inside[0].Depth.StencilReads & Mask[0].StencilReference) != 0);
	CHECK((Inside[0].StencilReference & Inside[0].Depth.StencilReads) == 0);
	CHECK(Inside[0].EntryMargin < Mask[0].EntryMargin);
	CHECK((Mask[0].Depth.IsWriting() && Inside[0].Depth.IsWriting()));
	// There its depth is set as far behind it, and the note taken away.
	CHECK((Back[0].Blend == ESceneBlend::None && Back[0].Depth.bDepthWrite && Back[0].Depth.Drawn == ESceneStencil::Zero));
	CHECK((Back[0].StencilReference == Inside[0].StencilReference && Back[0].Depth.StencilWrites == Inside[0].Depth.StencilWrites));
	CHECK(Back[0].EntryMargin == -Mask[0].EntryMargin);

	// A 3D model marks its pixels with a bit of its own, and leaves no note.
	const std::vector<FSceneRunDraw> Model = SortedDraws(RunOf(EFieldRunDepth::Mask, EFieldDepthRule::Model));
	REQUIRE(Model.size() == 1);
	CHECK((Model[0].StencilReference & Mask[0].StencilReference) == 0);
	CHECK(SortedDraws(RunOf(EFieldRunDepth::InsideMask, EFieldDepthRule::Model))[0].Depth.StencilWrites == 0);
	CHECK_FALSE(SortedDraws(RunOf(EFieldRunDepth::InsideMask, EFieldDepthRule::Model))[0].Depth.IsWriting());
}

TEST_CASE("The scenery keeps its order outside the marks and stands against the depth inside them", "[Scene]")
{
	FFieldDrawRun Run = RunOf(EFieldRunDepth::Masked);
	Run.bDepthWrite = true;
	const std::vector<FSceneRunDraw> Draws = SortedDraws(Run);
	REQUIRE(Draws.size() == 2);
	CHECK((Draws[0].Depth.Depth == ESceneCompare::Always && Draws[0].Depth.Stencil == ESceneCompare::Equal && Draws[0].Depth.bDepthWrite));
	CHECK((Draws[1].Depth.Depth == ESceneCompare::GreaterEqual && Draws[1].Depth.Stencil == ESceneCompare::NotEqual && Draws[1].Depth.bDepthWrite));
	// Sorted by depth itself, everywhere against the depth, a margin measured across its planes.
	const std::vector<FSceneRunDraw> Sorted = SortedDraws(RunOf(EFieldRunDepth::Masked, EFieldDepthRule::Scenery));
	REQUIRE(Sorted.size() == 1);
	CHECK((!Sorted[0].Depth.bStencil && Sorted[0].Depth.Depth == ESceneCompare::GreaterEqual && Sorted[0].bSlopeMargin && Sorted[0].EntryMargin < 0.0f));
}

TEST_CASE("A shadow lies on its floor where the drawing knows which way the floors face", "[Scene]")
{
	const FFieldDrawRun Run = RunOf(EFieldRunDepth::OutsideMask, EFieldDepthRule::Entry, EFieldPass::BlendAll);
	const std::vector<FSceneRunDraw> Ordered = SortedDraws(Run);
	REQUIRE(Ordered.size() == 1);
	CHECK((Ordered[0].Depth.Depth == ESceneCompare::Always && Ordered[0].ShadowHeights == FFloat2()));
	const std::vector<FSceneRunDraw> OnFloors = SortedDraws(Run, true);
	REQUIRE(OnFloors.size() == 2);
	CHECK((OnFloors[0].Depth.Depth == ESceneCompare::GreaterEqual && OnFloors[0].Depth == OnFloors[1].Depth));
	// Over a model's pixels (their bit the reference) only close to the floor.
	CHECK((OnFloors[0].StencilReference == 0 && OnFloors[1].StencilReference != 0));
	CHECK((OnFloors[0].ShadowHeights.X > OnFloors[1].ShadowHeights.X && OnFloors[1].ShadowHeights.X > 0.0f));
}

TEST_CASE("Each depth and stencil state has a number of its own", "[Scene]")
{
	std::map<uint32, FSceneDepthState> Known;
	for (uint8 Depth = 0; Depth <= static_cast<uint8>(EFieldRunDepth::OutsideMask); ++Depth)
	{
		for (const EFieldDepthRule Rule : {EFieldDepthRule::Entry, EFieldDepthRule::Model, EFieldDepthRule::Scenery})
		{
			for (const bool bWrite : {false, true})
			{
				FFieldDrawRun Run = RunOf(static_cast<EFieldRunDepth>(Depth), Rule);
				Run.bDepthWrite = bWrite;
				const std::vector<FSceneRunDraw> Draws = SortedDraws(Run, true);
				CHECK(!Draws.empty());
				for (const FSceneRunDraw& Draw : Draws)
				{
					const auto [Kept, bNew] = Known.emplace(Draw.Depth.Key(), Draw.Depth);
					CHECK(Kept->second == Draw.Depth);
				}
			}
		}
	}
	CHECK(Known.size() > 10);
}

TEST_CASE("The scene's screen fills a target's height, drawn where the scripts and a stretched picture leave it", "[Scene]")
{
	FFieldSceneDraw Draw;
	Draw.ProjectionDistance = 448.0f;
	const FFloat2 Scale = SceneProjectionScale(Draw, 1280, 640);
	CHECK((Scale.X == 2.0f && Scale.Y == 4.0f));
	CHECK(FieldScreenPlacement(1280, 896) == FFloat4(4.0f, 4.0f, 0.0f, 0.0f));
	CHECK(FieldScreenPlacement(1920, 896) == FFloat4(4.0f, 4.0f, 320.0f, 0.0f));

	CHECK(SceneScissor(Draw, 1920, 896) == FDisplayRect{0, 0, 1920, 896});
	Draw.bClipped = true;
	Draw.Clip = {8, 16, 100, 50};
	CHECK(SceneScissor(Draw, 1920, 896) == FDisplayRect{352, 64, 400, 200});
	// A staged scene keeps to 21:9 on a wider target.
	Draw.PictureStretch.bStaged = true;
	Draw.bClipped = false;
	CHECK(SceneScissor(Draw, 1920, 1008) == FDisplayRect{0, 0, 1920, 1008});
	CHECK(SceneScissor(Draw, 3584, 1008) == FDisplayRect{616, 0, 2352, 1008});
	Draw.bClipped = true;
	Draw.Clip = {0, 0, 320, 224};
	CHECK(SceneScissor(Draw, 3584, 1008) == FDisplayRect{1072, 0, 1440, 1008});
}

TEST_CASE("The screen's wave runs across a wide target and eases to nothing at its edges", "[Scene]")
{
	constexpr float Cell = static_cast<float>(FFieldScreenWave::CellSize);
	FFieldSceneDraw Draw;
	Draw.WaveGrid = {{{12.0f, 8.0f}, {10.0f, 8.0f}}};
	Draw.WideWaveGrid = {{{-75.0f, 0.0f}, {-80.0f, 0.0f}}, {{-80.0f + Cell + 6.0f, 0.0f}, {-80.0f + Cell, 0.0f}}, {{164.0f, 0.0f}, {160.0f, 0.0f}}};
	const std::vector<FFloat4> Screen = SceneWaveVertices(Draw, 1280, 896);
	REQUIRE(Screen.size() == 7);
	// First the whole target as it is, then the grid.
	for (std::size_t Vertex = 0; Vertex < 6; ++Vertex)
	{
		CHECK((Screen[Vertex].X == Screen[Vertex].Z && Screen[Vertex].Y == Screen[Vertex].W));
		CHECK(((Screen[Vertex].X == 0.0f || Screen[Vertex].X == 320.0f) && (Screen[Vertex].Y == 0.0f || Screen[Vertex].Y == 224.0f)));
	}
	CHECK(Screen[6] == FFloat4(12.0f, 8.0f, 10.0f, 8.0f));
	const std::vector<FFloat4> Wide = SceneWaveVertices(Draw, 1920, 896);
	REQUIRE(Wide.size() == 9);
	CHECK((Wide[0].X == -80.0f && Wide[1].X == 400.0f));
	CHECK(Wide[6] == FFloat4(-80.0f, 0.0f, -80.0f, 0.0f));
	CHECK(Wide[7] == FFloat4(-80.0f + Cell + 3.0f, 0.0f, -80.0f + Cell, 0.0f));
	CHECK(Wide[8] == FFloat4(164.0f, 0.0f, 160.0f, 0.0f));
}

TEST_CASE("A scene's pixel shader holds what its filters and pictures need and no more", "[Scene]")
{
	using enum EFieldTextureFilter;
	std::set<uint32> Numbers;
	for (const bool bReplaced : {false, true})
	{
		const FScenePixelShader Plain = ScenePixelShader(Nearest, Nearest, bReplaced);
		CHECK((Plain.bReplaced == bReplaced && !Plain.bFiltered && !Plain.bUpscaled));
		for (const auto& [Filter, SpriteFilter] : {std::pair{Crisp, Nearest}, std::pair{Nearest, Bilinear}, std::pair{Bilinear, Crisp}})
		{
			const FScenePixelShader Filtered = ScenePixelShader(Filter, SpriteFilter, bReplaced);
			CHECK((Filtered.bReplaced == bReplaced && Filtered.bFiltered && !Filtered.bUpscaled));
			Numbers.insert(Filtered.Index());
		}
		for (const auto& [Filter, SpriteFilter] : {std::pair{Upscaled, Nearest}, std::pair{Crisp, Upscaled}})
		{
			const FScenePixelShader Larger = ScenePixelShader(Filter, SpriteFilter, bReplaced);
			CHECK((Larger.bReplaced == bReplaced && Larger.bFiltered && Larger.bUpscaled));
			Numbers.insert(Larger.Index());
		}
		Numbers.insert(Plain.Index());
	}
	// Each has a number of its own.
	CHECK(Numbers.size() == FScenePixelShader::Count);
	CHECK(*Numbers.rbegin() == FScenePixelShader::Count - 1);
}

TEST_CASE("A scene has four samples a pixel under MSAA, but one on the Adreno 6xx adapters of Android", "[Scene]")
{
	CHECK(SceneSamples(EFieldAntiAliasing::Msaa) == 4);
	CHECK(SceneSamples(EFieldAntiAliasing::None) == 1);
	CHECK(SceneSamples(EFieldAntiAliasing::Supersampling) == 1);
	for (const std::string_view Adapter : {"Adreno (TM) 610", "Adreno (TM) 618", "adreno (tm) 650", "Adreno (TM) 660 Vulkan"})
	{
		CHECK(SceneSamples(EFieldAntiAliasing::Msaa, Adapter) == 1);
	}
	for (const std::string_view Adapter : {"Adreno (TM) 740", "Adreno (TM) 6100", "Adreno (TM) 6", "Mali-G710"})
	{
		CHECK(SceneSamples(EFieldAntiAliasing::Msaa, Adapter) == 4);
	}
}
