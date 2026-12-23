#include "Scene/BattleTransitionDraw.h"

#include "Graphics/SpriteDrawing.h"
#include "Scene/ScenePasses.h"

#include <algorithm>
#include <utility>

namespace Weltall
{
	namespace
	{
		/** A colour that leaves the picture's texels as they are. */
		constexpr float TransitionNeutralColor = 128.0f;
		/** A corner this near the eye or behind it has no place on the screen. */
		constexpr float TransitionNearestCorner = 1.0f;

		/** Where the transitions' own projection puts a corner on the screen; false when it has no place there. */
		bool ProjectTransitionCorner(const FGteMatrix& Matrix, const FGteVector& Corner, FFloat2& Screen)
		{
			const std::array<float, 3> View = ViewPoint(Matrix, Corner);
			const float Scale = static_cast<float>(FBattleShatter::ProjectionDistance) / std::max(View[2], TransitionNearestCorner);
			Screen = FFloat2(View[0] * Scale + FBattleShatter::ScreenCentreX, View[1] * Scale + FBattleShatter::ScreenCentreY);
			return View[2] >= TransitionNearestCorner;
		}
	}

	void FBattleTransitionDrawBuilder::Reset()
	{
		LatestFrame = None;
		bPrevious = false;
	}

	bool FBattleTransitionDrawBuilder::BeginFrame(int32 Frame)
	{
		if (Frame == LatestFrame)
		{
			return false;
		}
		bPrevious = LatestFrame != None && Frame == LatestFrame + 1;
		std::swap(Latest, Previous);
		Backgrounds[0] = Backgrounds[1];
		LatestFrame = Frame;
		return true;
	}

	void FBattleTransitionDrawBuilder::Take(const FBattleDefaultTransition& Transition)
	{
		const std::size_t Buffer = static_cast<std::size_t>(Transition.Buffer());
		Latest.clear();
		// In the order the transition links them: side by side, row by row, column by column.
		for (int32 Side = 0; Side < FBattleShatter::Sides; ++Side)
		{
			for (int32 Row = 0; Row < FBattleShatter::Rows; ++Row)
			{
				for (int32 Column = FBattleShatterWings::FirstColumn; Column < FBattleShatterWings::EndColumn; ++Column)
				{
					const bool bWing = Column < 0 || Column >= FBattleShatter::Columns;
					const FBattleScreenShard& Shard = bWing ? Transition.Wings().Shard(Side, Row, Column) : Transition.Shatter().Shard(Side, Row, Column);
					FTriangle& Drawn = Latest.emplace_back();
					const std::array<std::array<int32, 2>, 3> Pixels = FBattleShatter::PicturePixels(Side, Row, Column);
					const FGteMatrix Matrix = FBattleShatter::DrawMatrix(Shard);
					bool bOnScreen = Shard.Position[2] > FBattleShatter::NearestDrawn;
					for (std::size_t Corner = 0; Corner < 3; ++Corner)
					{
						bOnScreen &= ProjectTransitionCorner(Matrix, FBattleShatter::Corners[static_cast<std::size_t>(Side)][Corner], Drawn.Corners[Corner]);
						Drawn.Pixels[Corner] = FFloat2(static_cast<float>(Pixels[Corner][0]), static_cast<float>(Pixels[Corner][1]));
						Drawn.Shades[Corner] = static_cast<float>(Shard.Colors[Buffer][0]) / TransitionNeutralColor;
					}
					if (bOnScreen)
					{
						Drawn.Entry = FBattleShatter::DrawEntry(Shard, Side);
					}
				}
			}
		}
	}

	void FBattleTransitionDrawBuilder::Take(const FBattleScreenMesh& Mesh, int32 Buffer)
	{
		Mesh.Draw(Buffer, -Mesh.WingColumns(), Mesh.Columns() + Mesh.WingColumns(), MeshTriangles);
		Latest.clear();
		for (const FBattleMeshTriangle& Triangle : MeshTriangles)
		{
			FTriangle& Drawn = Latest.emplace_back();
			const FBattleMeshLink Link = Mesh.Link(Triangle);
			bool bOnScreen = Link.bLinked;
			for (std::size_t Corner = 0; Corner < 3; ++Corner)
			{
				bOnScreen &= ProjectTransitionCorner(Triangle.Matrix, Triangle.Corners[Corner], Drawn.Corners[Corner]);
				Drawn.Pixels[Corner] = FFloat2(static_cast<float>(Triangle.Pixels[Corner][0]), static_cast<float>(Triangle.Pixels[Corner][1]));
				Drawn.Shades[Corner] = static_cast<float>(Triangle.Colors[Corner]) / TransitionNeutralColor;
			}
			if (bOnScreen)
			{
				Drawn.Entry = Link.Entry;
			}
		}
	}

	void FBattleTransitionDrawBuilder::Finish(float Alpha, FBattleTransitionDraw& Draw)
	{
		if (bNewFrame)
		{
			// The far entries first; within an entry, the triangle linked last.
			Order.clear();
			for (std::size_t Index = Latest.size(); Index-- > 0;)
			{
				if (Latest[Index].Entry != None)
				{
					Order.push_back(Index);
				}
			}
			std::stable_sort(Order.begin(), Order.end(), [this](std::size_t A, std::size_t B) { return Latest[A].Entry > Latest[B].Entry; });
		}
		const bool bBlended = bPrevious && Previous.size() == Latest.size();
		const float Along = bBlended ? std::clamp(Alpha, 0.0f, 1.0f) : 1.0f;
		const float Background = Lerp(Backgrounds[0], Backgrounds[1], Along);
		Draw.Background = FFloat3(Background, Background, Background);
		Draw.Vertices.clear();
		Draw.Shades.clear();
		for (const std::size_t Index : Order)
		{
			const FTriangle& Now = Latest[Index];
			// A triangle the frame before did not draw starts where this one has it.
			const FTriangle& Before = bBlended && Previous[Index].Entry != None ? Previous[Index] : Now;
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				const FFloat2 Place = Lerp(Before.Corners[Corner], Now.Corners[Corner], Along);
				Draw.Vertices.emplace_back(Place.X, Place.Y, Now.Pixels[Corner].X, Now.Pixels[Corner].Y);
				Draw.Shades.push_back(Lerp(Before.Shades[Corner], Now.Shades[Corner], Along));
			}
		}
	}

	void FBattleTransitionDrawBuilder::Build(const FBattleDefaultTransition& Transition, int32 Frame, float Alpha, FBattleTransitionDraw& Draw)
	{
		bNewFrame = BeginFrame(Frame);
		if (bNewFrame)
		{
			Take(Transition);
			Backgrounds[1] = static_cast<float>(Transition.Backgrounds()[static_cast<std::size_t>(Transition.Buffer())][0]) / 255.0f;
		}
		// A shard keeps a black pixel of the picture: its texels never blend.
		Draw.Blend = EFieldPictureBlend::Opaque;
		Finish(Alpha, Draw);
	}

	void FBattleTransitionDrawBuilder::Build(const FBattleScreenMesh& Mesh, int32 Buffer, int32 Frame, float Alpha, FBattleTransitionDraw& Draw)
	{
		bNewFrame = BeginFrame(Frame);
		if (bNewFrame)
		{
			Take(Mesh, Buffer);
			Backgrounds[1] = 0.0f;
		}
		Draw.Blend = Mesh.Blend() == EBlendMode::Add ? EFieldPictureBlend::Add : EFieldPictureBlend::Average;
		Finish(Alpha, Draw);
	}

	FFieldPictureDraw BattleTransitionTriangles(const FBattleTransitionDraw& Draw, const FDisplayRect& Area)
	{
		const float Width = static_cast<float>(Area.Width);
		const float Height = static_cast<float>(Area.Height);
		const FFloat4 Placement = FieldScreenPlacement(Area.Width, Area.Height);
		FFieldPictureDraw Triangles;
		Triangles.Vertices = Draw.Vertices;
		Triangles.Shades = Draw.Shades;
		Triangles.Blend = Draw.Blend;
		Triangles.Placement = {Placement.X, Placement.Y, Placement.Z + static_cast<float>(Area.X), Placement.W + static_cast<float>(Area.Y)};
		Triangles.SourcePlacement = {Placement.X / Width, Placement.Y / Height, Placement.Z / Width, Placement.W / Height};
		Triangles.bScissor = true;
		Triangles.Scissor = Area;
		return Triangles;
	}
}
