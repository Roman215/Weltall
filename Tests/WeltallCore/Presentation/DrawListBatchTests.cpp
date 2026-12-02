#include "Graphics/TextureRegion.h"
#include "Presentation/DrawListBatch.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

namespace
{
	const FDrawTexture Sheet{0, {704, 256, ETextureDepth::Indexed4, EBlendMode::AddQuarter}, {0, 480}};

	/** A 320 x 224 screen filling a 1280 x 896 target at four pixels a pixel. */
	constexpr FDrawListTarget FourTimes{1280, 896, {0, 0, 1280, 896}, {320, 224}};

	FDrawPrimitive Rect(int16 X, int16 Y, int16 Width, int16 Height, FDrawColor Color)
	{
		return MakeGouraudRect({X, Y, Width, Height}, {Color, Color, Color, Color});
	}

	/** The frame of a list drawn as it is, or Alpha of the way from Previous's partners (Matches). */
	FDrawListFrame FrameOf(const FDrawList& List, const FDrawList* Previous = nullptr, const std::vector<int32>* Matches = nullptr, float Alpha = 1.0f)
	{
		FDrawListFrame Frame;
		Frame.Latest = &List;
		Frame.Previous = Previous;
		Frame.Matches = Matches;
		Frame.Alpha = Alpha;
		return Frame;
	}

	FDrawListBatch Build(const FDrawList& List, const FDrawListTarget& Target = FourTimes, const IDrawListLayers* Layers = nullptr)
	{
		FDrawListBatch Batch;
		BuildDrawListBatch(FrameOf(List), Target, Layers, Batch);
		return Batch;
	}

	/** Layers holding one texture, the sheet's, at layer 5. */
	class FSheetLayers final : public IDrawListLayers
	{
	public:
		virtual uint32 LayerOf(const FDrawTexture& Texture) const override { return Texture == Sheet ? 5 : DrawListNoTexture; }
	};
}

TEST_CASE("A draw list's four-point polygon is drawn as the triangles (0, 1, 2) and (1, 2, 3)", "[Presentation]")
{
	FDrawList List;
	List.Primitives.push_back(MakeGouraudRect({10, 20, 30, 40}, {FDrawColor{1, 2, 3}, FDrawColor{4, 5, 6}, FDrawColor{7, 8, 9}, FDrawColor{10, 11, 12}}));
	FDrawPrimitive Flat = List.Primitives[0];
	Flat.bGouraud = false;
	Flat.CornerCount = 3;
	List.Primitives.push_back(Flat);
	const FDrawListBatch Batch = Build(List);
	REQUIRE(Batch.Vertices.size() == 9);
	const int32 Corners[6] = {0, 1, 2, 1, 2, 3};
	for (int32 Vertex = 0; Vertex < 6; ++Vertex)
	{
		const FDrawVertex& Corner = List.Primitives[0].Corners[static_cast<std::size_t>(Corners[Vertex])];
		CHECK(Batch.Vertices[static_cast<std::size_t>(Vertex)].X == Corner.X);
		CHECK(Batch.Vertices[static_cast<std::size_t>(Vertex)].Y == Corner.Y);
		CHECK(Batch.Vertices[static_cast<std::size_t>(Vertex)].R == Corner.Color.R);
	}
	// A flat primitive takes its first corner's color everywhere; untextured, it has no texture.
	CHECK(Batch.Vertices[8].R == 1.0f);
	CHECK(Batch.Vertices[8].A == 255.0f);
	CHECK(Batch.Vertices[8].Texture == DrawListNoTexture);
	CHECK(Batch.Vertices[0].ClipRight == 1024.0f);
	CHECK(Batch.Vertices[0].ClipBottom == 512.0f);
}

TEST_CASE("Opaque neighbours join one run, a semi-transparent textured primitive draws twice on its own", "[Presentation]")
{
	FDrawList List;
	List.Primitives.push_back(Rect(0, 0, 8, 8, {}));
	List.Primitives.push_back(Rect(8, 0, 8, 8, {}));
	FDrawPrimitive Sprite = MakeSprite(16, 0, 8, 8, Sheet, 0, 0);
	Sprite.Blend = EDrawBlend::SemiTransparent;
	List.Primitives.push_back(Sprite);
	List.Primitives.push_back(Rect(24, 0, 8, 8, {}));
	FDrawPrimitive All = Sprite;
	All.Blend = EDrawBlend::SemiTransparentAll;
	List.Primitives.push_back(All);
	FDrawPrimitive Fill = Rect(0, 8, 8, 8, {});
	Fill.Blend = EDrawBlend::SemiTransparent;
	Fill.UntexturedBlend = EBlendMode::Subtract;
	List.Primitives.push_back(Fill);
	const FDrawListBatch Batch = Build(List);
	REQUIRE(Batch.Runs.size() == 6);
	CHECK(Batch.Runs[0].FirstVertex == 0);
	CHECK(Batch.Runs[0].VertexCount == 12);
	CHECK(Batch.Runs[0].Pass == EDrawListPass::Opaque);
	CHECK(Batch.Runs[1].Pass == EDrawListPass::PlainTexels);
	CHECK(Batch.Runs[2].Pass == EDrawListPass::SemiTransparentTexels);
	CHECK(Batch.Runs[1].FirstVertex == 12);
	CHECK(Batch.Runs[2].FirstVertex == 12);
	CHECK(Batch.Runs[2].Mode == EBlendMode::AddQuarter);
	// The opaque rectangle after the sprite does not join the runs before the sprite's second draw.
	CHECK(Batch.Runs[3].Pass == EDrawListPass::Opaque);
	CHECK(Batch.Runs[3].FirstVertex == 18);
	CHECK(Batch.Runs[4].Pass == EDrawListPass::BlendAll);
	CHECK(Batch.Runs[4].Mode == EBlendMode::AddQuarter);
	CHECK(Batch.Runs[5].Pass == EDrawListPass::BlendAll);
	CHECK(Batch.Runs[5].Mode == EBlendMode::Subtract);
}

TEST_CASE("A draw list run's blend follows the GPU's four modes", "[Presentation]")
{
	const auto Run = [](EDrawListPass Pass, EBlendMode Mode) { return FDrawListRun{0, 3, Pass, Mode, true}; };
	CHECK(BlendOf(Run(EDrawListPass::Opaque, EBlendMode::Subtract)) == EDrawListBlend::Replace);
	CHECK(BlendOf(Run(EDrawListPass::PlainTexels, EBlendMode::Add)) == EDrawListBlend::Replace);
	CHECK(BlendOf(Run(EDrawListPass::SemiTransparentTexels, EBlendMode::Average)) == EDrawListBlend::Average);
	CHECK(BlendOf(Run(EDrawListPass::BlendAll, EBlendMode::Subtract)) == EDrawListBlend::Subtract);
	CHECK(BlendOf(Run(EDrawListPass::BlendAll, EBlendMode::Add)) == EDrawListBlend::Add);
	CHECK(BlendOf(Run(EDrawListPass::BlendAll, EBlendMode::AddQuarter)) == EDrawListBlend::Add);
	CHECK(ColorScaleOf(Run(EDrawListPass::BlendAll, EBlendMode::AddQuarter)) == 0.25f);
	CHECK(ColorScaleOf(Run(EDrawListPass::PlainTexels, EBlendMode::AddQuarter)) == 1.0f);
	CHECK(OutputAlphaOf(Run(EDrawListPass::SemiTransparentTexels, EBlendMode::Average)) == 0.5f);
	CHECK(OutputAlphaOf(Run(EDrawListPass::Opaque, EBlendMode::Average)) == 1.0f);
	CHECK(OutputAlphaOf(Run(EDrawListPass::BlendAll, EBlendMode::Add)) == 1.0f);
}

TEST_CASE("A matched primitive is drawn Alpha of the way from the tick before", "[Presentation]")
{
	FDrawList Earlier;
	Earlier.Primitives.push_back(MakeSprite(0, 0, 8, 8, Sheet, 0, 0, {0, 0, 0}));
	FDrawList Later;
	Later.Primitives.push_back(MakeSprite(40, 20, 8, 8, Sheet, 16, 32, {128, 64, 32}));
	const std::vector<int32> Matches{0};
	FDrawListFrame Frame = FrameOf(Later, &Earlier, &Matches, 0.25f);
	FDrawListBatch Batch;
	BuildDrawListBatch(Frame, FourTimes, nullptr, Batch);
	REQUIRE(Batch.Vertices.size() == 6);
	CHECK(Batch.Vertices[0].X == 10.0f);
	CHECK(Batch.Vertices[0].Y == 5.0f);
	CHECK(Batch.Vertices[0].U == 4.0f);
	CHECK(Batch.Vertices[0].V == 8.0f);
	CHECK(Batch.Vertices[0].R == 32.0f);
	CHECK(Batch.Vertices[0].G == 16.0f);
	// Without a match it is drawn where it is.
	const std::vector<int32> None{-1};
	Frame.Matches = &None;
	BuildDrawListBatch(Frame, FourTimes, nullptr, Batch);
	CHECK(Batch.Vertices[0].X == 40.0f);
}

TEST_CASE("A primitive spanning the display reaches the whole target, past the game screen's sides", "[Presentation]")
{
	FDrawList List;
	FDrawPrimitive Fill = Rect(0, 0, 320, 224, {});
	Fill.bSpansDisplay = true;
	List.Primitives.push_back(Fill);
	// 16:9 with the 4:3-shaped screen in the middle: 240 target pixels of black each side.
	const FDrawListTarget Wide{1920, 1080, {240, 0, 1440, 1080}, {320, 224}};
	const FDrawListBatch Batch = Build(List, Wide);
	REQUIRE(Batch.Vertices.size() == 6);
	const float Left = -240.0f * 320.0f / 1440.0f;
	CHECK(Batch.Vertices[0].X == Left);
	CHECK(Batch.Vertices[0].Y == 0.0f);
	CHECK(Batch.Vertices[5].X == 1680.0f * 320.0f / 1440.0f);
	CHECK(Batch.Vertices[5].Y == 224.0f);
}

TEST_CASE("Right-anchored primitives move with the frame's shift, or are hidden", "[Presentation]")
{
	FDrawList List;
	FDrawPrimitive Anchored = Rect(300, 0, 20, 8, {});
	Anchored.bAnchorRight = true;
	List.Primitives.push_back(Anchored);
	List.Primitives.push_back(Rect(0, 0, 20, 8, {}));
	FDrawListFrame Frame = FrameOf(List);
	// 32 target pixels at four a pixel: 8 of the screen's.
	Frame.RightShift = 32;
	FDrawListBatch Batch;
	BuildDrawListBatch(Frame, FourTimes, nullptr, Batch);
	REQUIRE(Batch.Vertices.size() == 12);
	CHECK(Batch.Vertices[0].X == 308.0f);
	CHECK(Batch.Vertices[0].ClipLeft == 8.0f);
	CHECK(Batch.Vertices[6].X == 0.0f);
	Frame.bHideRightAnchored = true;
	BuildDrawListBatch(Frame, FourTimes, nullptr, Batch);
	REQUIRE(Batch.Vertices.size() == 6);
	CHECK(Batch.Vertices[0].X == 0.0f);
}

TEST_CASE("A draw list vertex bounds its texels by the primitive's own, else its corners'", "[Presentation]")
{
	FDrawList List;
	List.Primitives.push_back(MakeSprite(0, 0, 16, 8, Sheet, 240, 248));
	FDrawPrimitive Own = List.Primitives[0];
	Own.Texels = FDrawTexels{1, 2, 3, 4};
	List.Primitives.push_back(Own);
	FDrawPrimitive Wrapping = List.Primitives[0];
	Wrapping.Corners[3].U = 260.0f;
	List.Primitives.push_back(Wrapping);
	const FDrawListBatch Batch = Build(List);
	REQUIRE(Batch.Vertices.size() == 18);
	// The sprite's right and bottom edges lie one past its last texel.
	CHECK(Batch.Vertices[0].TexelBounds == (240u | 248u << 8 | 255u << 16 | 255u << 24));
	CHECK(Batch.Vertices[6].TexelBounds == (1u | 2u << 8 | 3u << 16 | 4u << 24));
	CHECK(Batch.Vertices[12].TexelBounds == 0x000000FFu);
}

TEST_CASE("A draw list's textures come from VRAM through their page and CLUT, or from the layers holding them", "[Presentation]")
{
	FDrawList List;
	List.Primitives.push_back(MakeSprite(0, 0, 8, 8, Sheet, 0, 0));
	FDrawTexture Other = Sheet;
	Other.Clut.X = 16;
	List.Primitives.push_back(MakeSprite(8, 0, 8, 8, Other, 0, 0));
	const FDrawListBatch FromVram = Build(List);
	REQUIRE(FromVram.Vertices.size() == 12);
	CHECK(FromVram.Vertices[0].Texture == 0);
	CHECK(FromVram.Vertices[0].VramTexture == PackTextureView(Sheet.Page, Sheet.Clut));
	CHECK(FromVram.Vertices[6].VramTexture == PackTextureView(Other.Page, Other.Clut));
	CHECK(FromVram.Vertices[0].Flags == DrawListFlagModulate);
	const FSheetLayers Layers;
	const FDrawListBatch FromLayers = Build(List, FourTimes, &Layers);
	// The primitive whose texture is not among the layers is left out.
	REQUIRE(FromLayers.Vertices.size() == 6);
	CHECK(FromLayers.Vertices[0].Texture == 5);
	CHECK(FromLayers.Vertices[0].VramTexture == 0);
}

TEST_CASE("A draw list draws only in the game screen's rows of its target", "[Presentation]")
{
	CHECK(DrawListRows({1920, 1080, {240, 0, 1440, 1080}, {320, 224}}) == FDisplayRect{0, 0, 1920, 1080});
	CHECK(DrawListRows({1920, 1080, {0, 60, 1920, 960}, {320, 224}}) == FDisplayRect{0, 60, 1920, 960});
	CHECK(DrawListRows({800, 600, {0, -100, 800, 900}, {320, 224}}) == FDisplayRect{0, 0, 800, 600});
}
