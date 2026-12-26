#include "Scene/ScenePasses.h"

#include "Field/FieldScrolls.h"

#include <algorithm>
#include <cctype>

namespace Weltall
{
	namespace
	{
		bool FailsMultisampling(std::string_view AndroidAdapter)
		{
			constexpr std::string_view Family = "adreno (tm) 6";
			const auto IsSame = [](char Lowered, char Name) { return std::tolower(static_cast<unsigned char>(Name)) == Lowered; };
			if (AndroidAdapter.size() < Family.size() || !std::equal(Family.begin(), Family.end(), AndroidAdapter.begin(), IsSame))
			{
				return false;
			}
			const std::string_view Rest = AndroidAdapter.substr(Family.size());
			const auto IsDigit = [&Rest](std::size_t At) { return At < Rest.size() && std::isdigit(static_cast<unsigned char>(Rest[At])) != 0; };
			return IsDigit(0) && IsDigit(1) && !IsDigit(2);
		}

		/**
		 * The stencil's bits: the pixels the sprites mark, those the sprite being drawn drew, and those the 3D models mark
		 * (where a shadow is tested close to its floor). Inside the marks is inside either's.
		 */
		constexpr uint8 StencilMarked = 1;
		constexpr uint8 StencilDrawn = 2;
		constexpr uint8 StencilModel = 4;
		constexpr uint8 StencilMarks = StencilMarked | StencilModel;

		/**
		 * How far a sprite stands from its entry's far edge against the scenery: eight entries. The order
		 * decides between a sprite and the scenery within this depth of each other (a sprite's feet on the
		 * floor before them, a close pillar); beyond it, the depth.
		 */
		constexpr float SpriteMargin = 128.0f;

		/**
		 * How much nearer than their marks the sprites are drawn: all of one entry stand in one plane, which rounding tells apart
		 * from quad to quad once the view has moved on from the tick's. Entries lie 16 units apart.
		 */
		constexpr float SpriteTolerance = 2.0f;

		/**
		 * How far behind the nearest of the 3D models (the gears, the children's models) one may stand and still be drawn
		 * in the order: within it the order decides (details laid on a surface), beyond it the depth. The thinnest models
		 * seen from behind (a save point, 12 units through) must stand farther than it.
		 */
		constexpr float ModelMargin = 8.0f;

		/**
		 * How far behind the nearest surface of the scenery, across its plane, a piece may lie and still be drawn in the
		 * order when the scenery is sorted by depth: the maps lay their decals up to 3 units under the ground they show
		 * on (map 59's), so the order keeps them there; the pieces that cross farther apart are sorted by depth.
		 */
		constexpr float SceneryMargin = 4.0f;

		/**
		 * How far above a shadow's floor (view units) what was drawn before it must stand to hide it: a character's, and a
		 * gear's broad one, whose ground rises and falls more across it. A ledge or a wall between it and the eye hides it.
		 */
		constexpr FFloat2 ShadowHeights(64.0f, 256.0f);

		/**
		 * Over a model's polygons a shadow is tested this close to its floor: a gear stands on the ground the shadow lies on,
		 * so all of it but the soles of its feet stands in front of the floor behind it.
		 */
		constexpr FFloat2 OverModelShadowHeights(16.0f, 16.0f);

		/** The blend modes' share of the new pixel in B + F / 4, and the alpha of (B + F) / 2. */
		constexpr float QuarterShare = 0.25f;
		constexpr float HalfAlpha = 0.5f;

		constexpr FSceneDepthState Depth(ESceneCompare Compare, bool bWrite)
		{
			FSceneDepthState State;
			State.Depth = Compare;
			State.bDepthWrite = bWrite;
			return State;
		}

		/** Drawn only where the stencil's Marks compare so with the reference, leaving it. */
		constexpr FSceneDepthState Tested(ESceneCompare Compare, bool bWrite, ESceneCompare Stencil, uint8 Marks)
		{
			FSceneDepthState State = Depth(Compare, bWrite);
			State.bStencil = true;
			State.Stencil = Stencil;
			State.StencilReads = Marks;
			return State;
		}

		/** Against the depth, its pixels marked with a bit of the stencil. */
		constexpr FSceneDepthState Marking(uint8 Mark)
		{
			FSceneDepthState State = Tested(ESceneCompare::GreaterEqual, true, ESceneCompare::Always, 0xFF);
			State.Drawn = ESceneStencil::Replace;
			State.StencilWrites = Mark;
			return State;
		}

		ESceneBlend BlendOf(const FFieldDrawRun& Run)
		{
			if (Run.Depth == EFieldRunDepth::Mask || Run.Depth == EFieldRunDepth::MaskBesideModels || Run.Depth == EFieldRunDepth::MaskBesideMarks
				|| Run.Depth == EFieldRunDepth::PushedBack)
			{
				return ESceneBlend::None;
			}
			if (Run.Pass == static_cast<uint8>(EFieldPass::Opaque) || Run.Pass == static_cast<uint8>(EFieldPass::PlainTexels))
			{
				return ESceneBlend::Opaque;
			}
			return Run.Blend == EBlendMode::Average ? ESceneBlend::Average : Run.Blend == EBlendMode::Subtract ? ESceneBlend::Subtract : ESceneBlend::Add;
		}

		/**
		 * The margin a run's sprites and particles stand at from their entries' far edges, or its models and scenery from
		 * their own depth (the scenery's across its polygons' planes). A model's or the scenery's prepass stands a margin
		 * nearer, their drawing two: what lies within a margin behind the nearest is drawn in the order, what lies farther
		 * fails the depth.
		 */
		float EntryMarginOf(const FFieldDrawRun& Run)
		{
			switch (Run.Rule)
			{
			case EFieldDepthRule::Model:
				return Run.Depth == EFieldRunDepth::Mask ? -ModelMargin
					: Run.Depth == EFieldRunDepth::InsideMask || Run.Depth == EFieldRunDepth::Masked ? -2.0f * ModelMargin : 0.0f;
			case EFieldDepthRule::Scenery:
				if (Run.Depth == EFieldRunDepth::Mask || Run.Depth == EFieldRunDepth::MaskBesideModels || Run.Depth == EFieldRunDepth::MaskBesideMarks)
				{
					return -SceneryMargin;
				}
				return Run.Depth == EFieldRunDepth::Masked || Run.Depth == EFieldRunDepth::OverModels || Run.Depth == EFieldRunDepth::GroundOverModels
					? -2.0f * SceneryMargin : 0.0f;
			case EFieldDepthRule::Entry:
				break;
			}
			switch (Run.Depth)
			{
			case EFieldRunDepth::Mask:
				return -SpriteMargin;
			case EFieldRunDepth::InsideMask:
				return -SpriteMargin - SpriteTolerance;
			case EFieldRunDepth::PushedBack:
				return SpriteMargin;
			default:
				return 0.0f;
			}
		}

		/** Adds a run's draws, one for each depth and stencil state it is drawn with, each otherwise as Base. */
		void AddDraws(const FFieldDrawRun& Run, bool bShadowsOnFloors, const FSceneRunDraw& Base, std::vector<FSceneRunDraw>& Draws)
		{
			const auto Add = [&Base, &Draws](const FSceneDepthState& State, uint8 Reference = 0, const FFloat2& Heights = {})
			{
				FSceneRunDraw& Draw = Draws.emplace_back(Base);
				Draw.Depth = State;
				Draw.StencilReference = Reference;
				Draw.ShadowHeights = Heights;
			};
			const bool bScenery = Run.Rule == EFieldDepthRule::Scenery;
			switch (Run.Depth)
			{
			case EFieldRunDepth::None:
				Add(Depth(ESceneCompare::Always, false));
				break;
			case EFieldRunDepth::Mask:
				// The sprites mark their pixels with one bit, the models with the other; the scenery leaves its depth alone.
				if (bScenery)
				{
					Add(Depth(ESceneCompare::GreaterEqual, true));
				}
				else
				{
					const uint8 Mark = Run.Rule == EFieldDepthRule::Model ? StencilModel : StencilMarked;
					Add(Marking(Mark), Mark);
				}
				break;
			case EFieldRunDepth::MaskBesideModels:
				Add(Tested(ESceneCompare::GreaterEqual, true, ESceneCompare::Equal, StencilModel));
				break;
			case EFieldRunDepth::MaskBesideMarks:
				Add(Tested(ESceneCompare::GreaterEqual, true, ESceneCompare::Equal, StencilMarks));
				break;
			case EFieldRunDepth::Masked:
				if (bScenery)
				{
					// The scenery sorted by depth everywhere, against its prepass and the marks' depth.
					Add(Depth(ESceneCompare::GreaterEqual, false));
					break;
				}
				// Outside the marks as it is, inside them against the depth.
				Add(Tested(ESceneCompare::Always, Run.bDepthWrite, ESceneCompare::Equal, StencilMarks));
				Add(Tested(ESceneCompare::GreaterEqual, Run.bDepthWrite, ESceneCompare::NotEqual, StencilMarks));
				break;
			case EFieldRunDepth::GroundOverModels:
				if (bScenery)
				{
					// Beside every mark against its prepass and the marks' depth; over the models' (not the sprites') as the order draws it.
					Add(Tested(ESceneCompare::GreaterEqual, false, ESceneCompare::Equal, StencilMarks));
					Add(Tested(ESceneCompare::Always, false, ESceneCompare::Equal, StencilMarks), StencilModel);
					break;
				}
				// Outside the sprites' marks as the order draws it, over the models' too.
				Add(Tested(ESceneCompare::Always, false, ESceneCompare::Equal, StencilMarked));
				break;
			case EFieldRunDepth::OverModels:
				if (bScenery)
				{
					// Beside the models' marks against its prepass and the marks' depth; over them as the order draws it.
					Add(Tested(ESceneCompare::GreaterEqual, false, ESceneCompare::Equal, StencilModel));
					Add(Tested(ESceneCompare::Always, false, ESceneCompare::NotEqual, StencilModel));
					break;
				}
				// Outside the sprites' marks as the order draws it, over the models' too; inside them against the depth.
				Add(Tested(ESceneCompare::Always, false, ESceneCompare::Equal, StencilMarked));
				Add(Tested(ESceneCompare::GreaterEqual, Run.bDepthWrite, ESceneCompare::NotEqual, StencilMarked));
				break;
			case EFieldRunDepth::InsideMask:
			{
				// Inside the marks: the reference holds no mark's bit, so it is unequal there. A sprite notes where it drew.
				FSceneDepthState State = Tested(ESceneCompare::GreaterEqual, false, ESceneCompare::NotEqual, StencilMarks);
				if (Run.Rule != EFieldDepthRule::Model)
				{
					State.Drawn = ESceneStencil::Replace;
					State.StencilWrites = StencilDrawn;
				}
				Add(State, State.StencilWrites);
				break;
			}
			case EFieldRunDepth::PushedBack:
			{
				// Where it drew, its depth pushed back, the note cleared.
				FSceneDepthState State = Tested(ESceneCompare::Always, true, ESceneCompare::Equal, StencilDrawn);
				State.Drawn = ESceneStencil::Zero;
				State.StencilWrites = StencilDrawn;
				Add(State, StencilDrawn);
				break;
			}
			case EFieldRunDepth::OutsideMask:
			{
				if (!bShadowsOnFloors)
				{
					Add(Tested(ESceneCompare::Always, false, ESceneCompare::Equal, StencilMarks));
					break;
				}
				// Outside the marks against what stands well above the floor; over a model's pixels (not a sprite's), close to it.
				const FSceneDepthState State = Tested(ESceneCompare::GreaterEqual, false, ESceneCompare::Equal, StencilMarks);
				Add(State, 0, ShadowHeights);
				Add(State, StencilModel, OverModelShadowHeights);
				break;
			}
			}
		}
	}
	int32 SceneSamples(EFieldAntiAliasing AntiAliasing, std::string_view AndroidAdapter)
	{
		return AntiAliasing == EFieldAntiAliasing::Msaa && !FailsMultisampling(AndroidAdapter) ? ScenePasses::MsaaSamples : 1;
	}

	FScenePixelShader ScenePixelShader(EFieldTextureFilter Filter, EFieldTextureFilter SpriteFilter, bool bReplaced)
	{
		FScenePixelShader Shader;
		Shader.bReplaced = bReplaced;
		Shader.bFiltered = Filter != EFieldTextureFilter::Nearest || SpriteFilter != EFieldTextureFilter::Nearest;
		Shader.bUpscaled = UpscalesTextures(Filter, SpriteFilter);
		return Shader;
	}

	std::vector<FSceneRunDraw> SceneRunDraws(const FFieldSceneDraw& Draw, int32 First, int32 End)
	{
		const std::span<const FFieldDrawRun> Runs = std::span(Draw.Runs).subspan(static_cast<std::size_t>(First), static_cast<std::size_t>(End - First));
		std::vector<FSceneRunDraw> Draws;
		Draws.reserve(Runs.size() * 2);
		for (const FFieldDrawRun& Run : Runs)
		{
			const bool bBlended = Run.Pass == static_cast<uint8>(EFieldPass::SemiTransparentTexels) || Run.Pass == static_cast<uint8>(EFieldPass::BlendAll);
			FSceneRunDraw Base;
			Base.FirstVertex = Run.FirstVertex;
			Base.VertexCount = Run.VertexCount;
			Base.Pass = Run.Pass;
			Base.Blend = BlendOf(Run);
			Base.bWhole = Run.bWhole && Base.Blend == ESceneBlend::None;
			Base.EntryMargin = EntryMarginOf(Run);
			Base.bSlopeMargin = Run.Rule == EFieldDepthRule::Scenery;
			Base.ColorScale = bBlended && Run.Blend == EBlendMode::AddQuarter ? QuarterShare : 1.0f;
			Base.OutputAlpha = bBlended && Run.Blend == EBlendMode::Average ? HalfAlpha : 1.0f;
			if (Draw.bDepthBuffer)
			{
				AddDraws(Run, !Draw.FloorUp.IsZero(), Base, Draws);
			}
			else
			{
				Draws.push_back(Base);
			}
		}
		return Draws;
	}

	FFloat2 SceneProjectionScale(const FFieldSceneDraw& Draw, int32 Width, int32 Height)
	{
		// H times the clip units of one pixel of the original screen: its height fills the target's.
		const float Vertical = Draw.ProjectionDistance * 2.0f / ScenePasses::ScreenHeight;
		return FFloat2(Vertical * static_cast<float>(Height) / static_cast<float>(Width), Vertical);
	}

	FFloat4 FieldScreenPlacement(int32 Width, int32 Height)
	{
		const float Scale = static_cast<float>(Height) / ScenePasses::ScreenHeight;
		return FFloat4(Scale, Scale, static_cast<float>(Width) * 0.5f - ScenePasses::ScreenWidth * 0.5f * Scale, 0.0f);
	}

	FDisplayRect SceneScissor(const FFieldSceneDraw& Draw, int32 Width, int32 Height)
	{
		int32 Left = 0;
		int32 Top = 0;
		int32 Right = Width;
		int32 Bottom = Height;
		if (Draw.bClipped)
		{
			const FFloat4 Placement = FieldScreenPlacement(Width, Height);
			const auto Across = [&Placement, Width](int32 X) { return std::clamp(RoundToInt(static_cast<float>(X) * Placement.X + Placement.Z), 0, Width); };
			const auto Down = [&Placement, Height](int32 Y) { return std::clamp(RoundToInt(static_cast<float>(Y) * Placement.Y + Placement.W), 0, Height); };
			Left = Across(Draw.Clip.X);
			Top = Down(Draw.Clip.Y);
			Right = Across(Draw.Clip.X + Draw.Clip.Width);
			Bottom = Down(Draw.Clip.Y + Draw.Clip.Height);
		}
		if (Draw.PictureStretch.bStaged)
		{
			const FDisplayRect Area = FieldPictureArea(Width, Height);
			Left = std::max(Left, Area.X);
			Right = std::min(Right, Area.X + Area.Width);
		}
		return {Left, Top, std::max(Right - Left, 0), std::max(Bottom - Top, 0)};
	}

	std::vector<FFloat4> SceneWaveVertices(const FFieldSceneDraw& Draw, int32 Width, int32 Height)
	{
		const FFloat4 Placement = FieldScreenPlacement(Width, Height);
		const float Left = -Placement.Z / Placement.X;
		const float Right = (static_cast<float>(Width) - Placement.Z) / Placement.X;
		// A view that shows more than the screen is waved across its whole width.
		const bool bWide = Left < -0.5f / Placement.X && !Draw.WideWaveGrid.empty();
		const std::vector<FFieldWaveCorner>& Grid = bWide ? Draw.WideWaveGrid : Draw.WaveGrid;
		std::vector<FFloat4> Vertices;
		Vertices.reserve(Grid.size() + 6);
		for (const FFloat2& Corner : {FFloat2(Left, 0.0f), FFloat2(Right, 0.0f), FFloat2(Left, ScenePasses::ScreenHeight), FFloat2(Right, 0.0f),
				 FFloat2(Right, ScenePasses::ScreenHeight), FFloat2(Left, ScenePasses::ScreenHeight)})
		{
			Vertices.emplace_back(Corner.X, Corner.Y, Corner.X, Corner.Y);
		}
		constexpr float EasedAcross = 2.0f * FFieldScreenWave::CellSize;
		for (const FFieldWaveCorner& Corner : Grid)
		{
			// Across a wide view the sway eases to nothing over the last two cells before each side edge, which stays put as the screen's do.
			const float Eased = bWide ? std::clamp(std::min(Corner.Source.X - Left, Right - Corner.Source.X) / EasedAcross, 0.0f, 1.0f) : 1.0f;
			Vertices.emplace_back(Lerp(Corner.Source.X, Corner.Position.X, Eased), Corner.Position.Y, Corner.Source.X, Corner.Source.Y);
		}
		return Vertices;
	}
}
