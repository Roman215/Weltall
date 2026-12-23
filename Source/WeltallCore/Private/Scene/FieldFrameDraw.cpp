#include "Field/FieldFrame.h"
#include "Graphics/Texture.h"
#include "Scene/FieldDrawBuilder.h"
#include "Scene/FieldGearDraw.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace Weltall
{
	bool IsNearInWorld(const std::array<int32, 3>& A, const std::array<int32, 3>& B, int32 Limit)
	{
		for (std::size_t Axis = 0; Axis < 3; ++Axis)
		{
			if (std::abs(A[Axis] - B[Axis]) > Limit)
			{
				return false;
			}
		}
		return true;
	}

	void AddBlendedFieldObject(std::vector<FFloat4>& Objects, const FGteMatrix& From, const FGteMatrix& To, float Alpha)
	{
		AddBlendedFieldObject(Objects, FAffine::From(From), FAffine::From(To), Alpha);
	}

	void AddBlendedFieldObject(std::vector<FFloat4>& Objects, const FAffine& From, const FAffine& To, float Alpha)
	{
		float Columns[3][3];
		for (std::size_t Column = 0; Column < 3; ++Column)
		{
			const FFloat3 A(From.M[0][Column], From.M[1][Column], From.M[2][Column]);
			const FFloat3 B(To.M[0][Column], To.M[1][Column], To.M[2][Column]);
			FFloat3 Blended = Lerp(A, B, Alpha);
			const float Length = Lerp(A.Length(), B.Length(), Alpha);
			if (Blended.LengthSquared() > 0.0f)
			{
				Blended *= Length / Blended.Length();
			}
			Columns[Column][0] = Blended.X;
			Columns[Column][1] = Blended.Y;
			Columns[Column][2] = Blended.Z;
		}
		for (std::size_t Row = 0; Row < 3; ++Row)
		{
			const float Translation = Lerp(From.T[Row], To.T[Row], Alpha);
			Objects.emplace_back(Columns[0][Row], Columns[1][Row], Columns[2][Row], Translation);
		}
	}

	namespace
	{
		/** How far (view units) a frame's view may stand from its unrounded twin before the two are taken for different views (the original's eye wrapped). */
		constexpr float UnroundedReach = 256.0f;

		/** Every object's rows moved on by Move, a view-space point's way to where it is drawn, and the sprites' entries with them. */
		void MoveFieldSceneObjects(FFieldSceneDraw& Draw, const FAffine& Move)
		{
			FAffine Back;
			if (!Move.Invert(Back))
			{
				return;
			}
			const FFloat4 Depth = Draw.TickDepth;
			const auto Through = [&Back, &Depth](std::size_t Column) { return Back.M[0][Column] * Depth.X + Back.M[1][Column] * Depth.Y + Back.M[2][Column] * Depth.Z; };
			Draw.TickDepth = FFloat4(Through(0), Through(1), Through(2), Back.T[0] * Depth.X + Back.T[1] * Depth.Y + Back.T[2] * Depth.Z + Depth.W);
			for (std::size_t First = 0; First + 2 < Draw.Objects.size(); First += 3)
			{
				FFloat4* const Rows = &Draw.Objects[First];
				if (static_cast<int64>(First) >= Draw.FirstSpriteRow)
				{
					const std::array<float, 3> Moved = Move.Place({Rows[0].W, Rows[1].W, Rows[2].W});
					for (std::size_t Row = 0; Row < 3; ++Row)
					{
						Rows[Row].W = Moved[Row];
					}
					continue;
				}
				// The object's rows take its own points to view space, then they are moved.
				FAffine Object;
				for (std::size_t Row = 0; Row < 3; ++Row)
				{
					Object.M[Row] = {Rows[Row].X, Rows[Row].Y, Rows[Row].Z};
					Object.T[Row] = Rows[Row].W;
				}
				const FAffine Moved = Move.After(Object);
				for (std::size_t Row = 0; Row < 3; ++Row)
				{
					Rows[Row] = FFloat4(Moved.M[Row][0], Moved.M[Row][1], Moved.M[Row][2], Moved.T[Row]);
				}
			}
		}

		/** What takes a frame's view space to its unrounded view's, where the frame knows it and the two are one view. */
		bool UnroundingOf(const FFieldFrame& Frame, FAffine& Move)
		{
			const FAffine Drawn = FAffine::From(Frame.View.View);
			FAffine Back;
			if (!Frame.bUnrounded || !Drawn.Invert(Back))
			{
				return false;
			}
			const std::array<float, 3> Target{static_cast<float>(Frame.Target[0]), static_cast<float>(Frame.Target[1]), static_cast<float>(Frame.Target[2])};
			if ((FFloat3(Drawn.Place(Target)) - FFloat3(Frame.UnroundedView.Place(Target))).Length() > UnroundedReach)
			{
				return false;
			}
			Move = Frame.UnroundedView.After(Back);
			return true;
		}
	}

	void UnroundFieldSceneView(FFieldSceneDraw& Draw, const FFieldFrame& Latest, const FFieldFrame* Previous, float Alpha)
	{
		FAffine Move;
		if (!UnroundingOf(Latest, Move))
		{
			return;
		}
		// Between ticks, Alpha of the way from the tick before's: both are all but the identity.
		FAffine Before;
		if (Previous != nullptr && UnroundingOf(*Previous, Before))
		{
			for (std::size_t Row = 0; Row < 3; ++Row)
			{
				for (std::size_t Column = 0; Column < 3; ++Column)
				{
					Move.M[Row][Column] = Lerp(Before.M[Row][Column], Move.M[Row][Column], Alpha);
				}
				Move.T[Row] = Lerp(Before.T[Row], Move.T[Row], Alpha);
			}
		}
		MoveFieldSceneObjects(Draw, Move);
	}

	void MoveFieldSceneView(FFieldSceneDraw& Draw, const FAffine& From, const FAffine& To)
	{
		FAffine Back;
		if (From.Invert(Back))
		{
			// A view-space point back to the world, then into To's view.
			MoveFieldSceneObjects(Draw, To.After(Back));
		}
	}

	namespace
	{
		/** The camera cut rather than moved when its eye or target jumped this far, or its view turned further than this cosine's angle. */
		constexpr int32 CutDistance = 1024;
		constexpr float CutCosine = 0.866f;

		bool IsNear(const std::array<int32, 3>& A, const std::array<int32, 3>& B, int32 Limit)
		{
			return IsNearInWorld(A, B, Limit);
		}

		FFloat3 Forward(const FFieldView& View)
		{
			const auto& Row = View.View.M[2];
			return FFloat3(Row[0], Row[1], Row[2]).Normalized();
		}

		/** Whether two ticks' frames follow each other without a cut, so what moves between them can be drawn in between. */
		bool AreContinuous(const FFieldFrame& Latest, const FFieldFrame& Previous)
		{
			return Latest.Tick == Previous.Tick + 1 && Latest.bSceneDrawn && Previous.bSceneDrawn && IsNear(Latest.Eye, Previous.Eye, CutDistance)
				&& IsNear(Latest.Target, Previous.Target, CutDistance) && Dot(Forward(Latest.View), Forward(Previous.View)) >= CutCosine;
		}

		/** The views a frame is drawn between, each looking at its camera's target. */
		FViewBlend ViewsBetween(const FFieldFrame& Latest, const FFieldFrame* Before, float Alpha)
		{
			if (Before == nullptr)
			{
				return {};
			}
			const auto Focus = [](const FFieldFrame& Frame)
			{ return std::array<float, 3>{static_cast<float>(Frame.Target[0]), static_cast<float>(Frame.Target[1]), static_cast<float>(Frame.Target[2])}; };
			return FViewBlend::Make(FAffine::From(Before->View.View), Focus(*Before), FAffine::From(Latest.View.View), Focus(Latest), Alpha);
		}

		void AddObject(std::vector<FFloat4>& Objects, const FGteMatrix& Matrix)
		{
			AddBlendedFieldObject(Objects, Matrix, Matrix, 1.0f);
		}

		int32 EntryOf(const FFieldFrame& Frame, const FFieldDrawItem& Item)
		{
			switch (Item.Kind)
			{
			case EFieldDrawKind::Character:
				return Frame.Quads[Item.Index].Quad.OtIndex;
			case EFieldDrawKind::Particle:
				return Frame.Particles[Item.Index].OtIndex;
			case EFieldDrawKind::Backdrop:
				return Frame.Backdrop.Entry;
			case EFieldDrawKind::Gear:
				return Item.Gear == EFieldGearDraw::Cloth ? Frame.Gears.Cloths[Item.Index].Bucket : Frame.Gears.Polygons[Item.Index].Bucket;
			case EFieldDrawKind::SpriteModel:
				return Frame.SpriteModels.Polygons[Item.Index].Bucket;
			default:
				return Frame.Scenery.Polygons[Item.Index].Bucket;
			}
		}

		/**
		 * The screen wave's grid as triangles: each cell's corners Alpha of the way from the tick before's (Then, when it
		 * has as many), showing its own 16 x 16 pixels. The cells are in rows of Columns, the first FirstColumn columns from the screen's left.
		 */
		void AddWaveGrid(std::span<const FFieldScreenWaveCell> Cells, std::span<const FFieldScreenWaveCell> Then, int32 Columns, int32 FirstColumn,
			float Alpha, std::vector<FFieldWaveCorner>& Grid)
		{
			constexpr float Cell = FFieldScreenWave::CellSize;
			const bool bBlends = Then.size() == Cells.size();
			for (int32 Index = 0; Index < static_cast<int32>(Cells.size()); ++Index)
			{
				const FFieldScreenWaveCell& Now = Cells[static_cast<std::size_t>(Index)];
				const float Column = static_cast<float>(Index % Columns + FirstColumn) * Cell;
				const float Row = static_cast<float>(Index / Columns) * Cell;
				for (const int32 Corner : QuadTriangleCorners)
				{
					const std::array<int32, 2>& At = Now.Corners[static_cast<std::size_t>(Corner)];
					FFloat2 Position(static_cast<float>(At[0]), static_cast<float>(At[1]));
					if (bBlends)
					{
						const std::array<int32, 2>& Was = Then[static_cast<std::size_t>(Index)].Corners[static_cast<std::size_t>(Corner)];
						Position = Lerp(FFloat2(static_cast<float>(Was[0]), static_cast<float>(Was[1])), Position, Alpha);
					}
					Grid.push_back({Position, FFloat2(Column + ((Corner & 1) != 0 ? Cell : 0.0f), Row + ((Corner & 2) != 0 ? Cell : 0.0f))});
				}
			}
		}
	}

	bool BuildFieldFrameDraw(const FFieldScene& Scene, const FFieldFrame& Latest, const FFieldFrame* Previous, float Alpha,
		const FFieldSceneMesh& Mesh, const FFieldRenderOptions& Options, FFieldSceneDraw& Draw, FTexelKindCache* TexelKinds, IScenePictures* Packs, const FVram* SpriteVram)
	{
		Draw.Objects.clear();
		Draw.FirstSpriteRow = std::numeric_limits<int32>::max();
		Draw.TickDepth = FFloat4(0.0f, 0.0f, 1.0f, 0.0f);
		Draw.Colors.clear();
		Draw.DynamicCorners.clear();
		Draw.DynamicPolygons.clear();
		Draw.SpriteCells.clear();
		Draw.Pictures.clear();
		Draw.Order.clear();
		Draw.Runs.clear();
		Draw.WaveGrid.clear();
		Draw.WideWaveGrid.clear();
		Draw.bWave = false;
		Draw.WaveRuns = 0;
		Draw.ParticleCorners = 0;
		Draw.SpriteModelCorners.clear();
		std::fill(Draw.Redirects.begin(), Draw.Redirects.end(), FFieldSceneDraw::NoRedirect);
		Draw.bGearsDrawn = false;
		Draw.PictureStretch.bStaged = false;
		const FMdlColor& Background = Latest.Background;
		// The GPU clears the screen in 15-bit colour: a texel of the same colour meets the background exactly.
		Draw.Background = SceneColor(FilledChannel(Background.R), FilledChannel(Background.G), FilledChannel(Background.B));
		Draw.Filter = Options.Filter;
		Draw.SpriteFilter = Options.SpriteFilter;
		Draw.AntiAliasing = Options.AntiAliasing;
		Draw.bDepthBuffer = Options.Sorting != EFieldSorting::PaintersOrder;
		Draw.ProjectionDistance = Latest.View.ProjectionDistance;
		// The world's up is -y: the view's second column turned the other way.
		const FGteMatrix& WorldToView = Latest.View.View;
		Draw.FloorUp = -FFloat3(WorldToView.M[0][1], WorldToView.M[1][1], WorldToView.M[2][1]).Normalized();
		const FVramRect& Clip = Latest.DrawClip;
		Draw.bClipped = Clip.X != 0 || Clip.Y != 0 || Clip.Width != FFieldScreenWave::ScreenWidth || Clip.Height != FFieldScreenWave::ScreenHeight;
		Draw.Clip = {static_cast<int16>(Clip.X), static_cast<int16>(Clip.Y), static_cast<int16>(Clip.Width), static_cast<int16>(Clip.Height)};
		if (!Latest.bSceneDrawn)
		{
			return false;
		}
		const FFieldFrame* Before = Previous != nullptr && AreContinuous(Latest, *Previous) ? Previous : nullptr;
		if (Before != nullptr)
		{
			Draw.ProjectionDistance = Lerp(static_cast<float>(Before->View.ProjectionDistance), Draw.ProjectionDistance, Alpha);
		}
		const FViewBlend Views = ViewsBetween(Latest, Before, Alpha);
		const std::vector<FFieldObjectView>& Objects = Latest.Scenery.Objects;
		const bool bObjectsPair = Before != nullptr && Before->Scenery.Objects.size() == Objects.size() && Before->SceneryWorld.size() == Objects.size();
		for (std::size_t Object = 0; Object < Objects.size(); ++Object)
		{
			if (bObjectsPair && IsNear(Before->SceneryWorld[Object], Latest.SceneryWorld[Object], FieldJumpDistance))
			{
				AddBlendedFieldObject(Draw.Objects, Views.Carry.After(Before->Scenery.Objects[Object].Exact), Objects[Object].Exact, Alpha);
			}
			else
			{
				AddBlendedFieldObject(Draw.Objects, Objects[Object].Exact, Objects[Object].Exact, 1.0f);
			}
		}
		AddObject(Draw.Objects, FGteMatrix::Identity());
		for (const FFieldPolygonView& Polygon : Latest.Scenery.Polygons)
		{
			const auto Pack = [](const FMdlColor& Color) { return static_cast<uint32>(Color.R | Color.G << 8 | Color.B << 16); };
			const uint32 Flags = Polygon.bFogged ? FieldColorFlags::Modulated : 0;
			Draw.Colors.emplace_back(Pack(Polygon.Colors[0]) | Flags, Pack(Polygon.Colors[1]), Pack(Polygon.Colors[2]), Pack(Polygon.Colors[3]));
		}
		Draw.bGearsDrawn = DoGearsFitMesh(Latest, Mesh);
		AddGearColors(Latest, Mesh, Draw);
		AddGearObjects(Latest, Before, Views, Draw);
		AddFieldCharacterQuads(Latest, Before, Views, Mesh, Draw, Packs, SpriteVram);
		AddFieldParticleQuads(Latest, Before, Views, Mesh, Draw);
		AddFieldSpriteModels(Latest, Before, Views, Mesh, Draw);
		AddFieldChangedModels(Scene, Latest, Before, Alpha, Mesh, Draw);
		AddFieldReleasedJoins(Scene, Latest, Before, Mesh, Draw);
		AddFieldBackdrop(Latest, Before, Views, Mesh, Draw);
		AddGearCloths(Latest, Before, Alpha, Mesh, Draw);
		AddFieldPictureStretch(Scene, Latest, Before, Views, Mesh, Draw);
		if (Before != nullptr)
		{
			MoveFieldSceneObjects(Draw, Views.Between);
		}
		FFieldDrawBuilder Builder(Scene, Latest.Scenery, Latest.Characters, Latest.Quads, Latest.Particles, Mesh, Draw, &Latest.Gears, &Latest.SpriteModels, TexelKinds);
		std::span<const FFieldDrawItem> Order = Latest.Order;
		std::size_t Waved = Order.size();
		if (Latest.bScreenWave)
		{
			// The wave redraws what the frame drew before its entry; the nearer entries are drawn over it.
			Waved = static_cast<std::size_t>(std::find_if(Order.begin(), Order.end(), [&Latest, &Scene](const FFieldDrawItem& Item)
			{
				const bool bBackground = Item.Kind == EFieldDrawKind::Backdrop
					|| (Item.Kind == EFieldDrawKind::Scenery && Scene.Objects[Scene.Polygons[Item.Index].Object].bBackground);
				return !bBackground && EntryOf(Latest, Item) <= FieldWaveBucket;
			}) - Order.begin());
		}
		const bool bSceneryByDepth = Options.Sorting == EFieldSorting::DepthBufferWithScenery;
		const auto Build = [&Builder, &Draw, bSceneryByDepth](std::span<const FFieldDrawItem> Items)
		{
			if (Draw.bDepthBuffer)
			{
				Builder.DepthBuffer(Items, bSceneryByDepth);
			}
			else
			{
				Builder.PaintersOrder(Items);
			}
		};
		Build(Order.first(Waved));
		if (Latest.bScreenWave)
		{
			Draw.bWave = true;
			Draw.WaveRuns = static_cast<int32>(Draw.Runs.size());
			const bool bBlends = Before != nullptr && Before->bScreenWave;
			AddWaveGrid(Latest.Wave, bBlends ? std::span<const FFieldScreenWaveCell>(Before->Wave) : std::span<const FFieldScreenWaveCell>(),
				FFieldScreenWave::Columns, 0, Alpha, Draw.WaveGrid);
			AddWaveGrid(Latest.WideWave, bBlends ? std::span<const FFieldScreenWaveCell>(Before->WideWave) : std::span<const FFieldScreenWaveCell>(),
				FFieldScreenWave::WideColumns, -FFieldScreenWave::WideMargin, Alpha, Draw.WideWaveGrid);
			Build(Order.subspan(Waved));
		}
		return Before != nullptr;
	}
}
