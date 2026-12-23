#include "Scene/BattleObjectsDraw.h"

#include "Battle/Show/BattleFrameBlend.h"
#include "Battle/Show/BattleObjectsFrame.h"
#include "Battle/Show/BattleShowFrame.h"
#include "Battle/Show/BattleShowObjects.h"
#include "Scene/FieldDrawBuilder.h"
#include "Gears/GearPackets.h"
#include "Graphics/SpriteDrawing.h"
#include "Scene/ScenePictures.h"
#include "Graphics/TextureRegion.h"

namespace Weltall
{
	namespace
	{
		/** The GPU code's bits: raw texels, semi-transparent. */
		constexpr uint8 BattleObjectRawCode = 1;
		constexpr uint8 BattleObjectSemiTransparentCode = 2;

		/**
		 * How a polygon meets a depth sorting: a 3D object's (a gear's) sorted by depth as a model, its floor shadow kept off what
		 * stands above its floor, the stage and the trails drawn in the order over the models (the stage sorted by depth beside
		 * them where the scenery is).
		 */
		enum class EBattleObjectRole : uint8
		{
			Model,
			Shadow,
			Stage,
			OverModels,
		};

		/** A polygon as its packet draws it: its corners in view space (three or four), its texels, its colours, its texture and code. */
		struct FBattleObjectPolygon
		{
			std::array<FFloat3, 4> Corners;
			int32 CornerCount = 3;
			std::array<FMdlUv, 4> Uvs{};
			std::array<FMdlColor, 4> Colors{};
			/** One colour a corner, else the first for all. */
			bool bGouraud = false;
			bool bTextured = false;
			uint16 TexturePage = 0;
			uint16 Clut = 0;
			/** The page and CLUT lie in the port's rows (a dress's kept performer pieces). */
			bool bPortRows = false;
			uint8 Code = 0;
			EBattleObjectRole Role = EBattleObjectRole::Model;
		};

		/** A point through Matrix into view space, then where the drawing between frames moves the latest frame's view space. */
		FFloat3 BattleObjectPoint(const FGteMatrix& Matrix, const FGteVector& Local, const FViewMove& Move)
		{
			const std::array<float, 3> View = MoveViewPoint(Move, ViewPoint(Matrix, Local));
			return FFloat3(View[0], View[1], View[2]);
		}

		const FViewMove& AnchorMove(const FBattleFrameBlend* Blend, std::size_t Anchor)
		{
			return Blend != nullptr && Anchor < Blend->Moves.size() ? Blend->Moves[Anchor] : UnmovedView;
		}

		const FViewMove& ViewMove(const FBattleFrameBlend* Blend)
		{
			return Blend != nullptr ? Blend->View : UnmovedView;
		}

		uint32 PackBattleObjectColor(const FMdlColor& Color)
		{
			return static_cast<uint32>(Color.R | Color.G << 8 | Color.B << 16);
		}

		uint32 PackBattleObjectTexel(uint32 U, uint32 V)
		{
			return U | V << 8;
		}

		/**
		 * Whether a polygon faces up as the eye sees it, within some 45 degrees: the ground the sprites stand on. An eye-facing
		 * normal's share along the world's up (the view's FloorUp, zero for the painter's order).
		 */
		bool FacesUp(const FBattleObjectPolygon& Polygon, const FFloat3& Up)
		{
			constexpr float GroundFacing = 0.7f;
			if (Up.IsZero()) return false;
			FFloat3 Normal = Cross(Polygon.Corners[1] - Polygon.Corners[0], Polygon.Corners[2] - Polygon.Corners[0]).Normalized();
			if (Dot(Normal, Polygon.Corners[0]) > 0.0f) Normal = -Normal;
			return Dot(Normal, Up) >= GroundFacing;
		}

		void AddBattleObjectPolygon(const FBattleObjectPolygon& Polygon, bool bSceneryByDepth, FFieldSceneDraw& Draw, std::vector<FScenePolygonItem>& Items)
		{
			FScenePolygonItem& Item = Items.emplace_back();
			Item.FirstCorner = static_cast<uint32>(Draw.DynamicCorners.size());
			Item.CornerCount = Polygon.CornerCount == 4 ? QuadCorners : 3;
			Item.bTextured = Polygon.bTextured;
			Item.bSemiTransparent = (Polygon.Code & BattleObjectSemiTransparentCode) != 0;
			Item.bModel = Polygon.Role == EBattleObjectRole::Model;
			Item.bShadow = Polygon.Role == EBattleObjectRole::Shadow;
			Item.bOverModels = Polygon.Role == EBattleObjectRole::Stage || Polygon.Role == EBattleObjectRole::OverModels;
			Item.bScenery = bSceneryByDepth && Polygon.Role == EBattleObjectRole::Stage;
			Item.bGround = Polygon.Role == EBattleObjectRole::Stage && FacesUp(Polygon, Draw.FloorUp);
			const uint32 Number = static_cast<uint32>(Draw.DynamicPolygons.size());
			for (uint32 At = 0; At < Item.CornerCount; ++At)
			{
				const std::size_t Corner = static_cast<std::size_t>(Polygon.CornerCount == 4 ? QuadTriangleCorners[At] : static_cast<int32>(At));
				FFieldSceneCorner& Out = Draw.DynamicCorners.emplace_back();
				Out.Position = Polygon.Corners[Corner];
				Out.TexCoord = FFloat2(Polygon.Uvs[Corner].U, Polygon.Uvs[Corner].V);
				Out.Polygon = Number;
				Out.Object = 0;
				Out.Corner = Polygon.bGouraud ? static_cast<uint32>(Corner) : 0;
			}
			FFieldScenePolygonState& State = Draw.DynamicPolygons.emplace_back();
			State.Texture = NoTextureView;
			if (Polygon.bTextured)
			{
				const FTexturePage Page = Polygon.bPortRows ? FTexturePage::FromPortAttribute(Polygon.TexturePage)
																	 : FTexturePage::FromAttribute(Polygon.TexturePage);
				const FClutPosition Clut = Polygon.bPortRows ? FClutPosition::FromPortAttribute(Polygon.Clut)
																	  : FClutPosition::FromAttribute(Polygon.Clut);
				State.Texture = PackTextureView(Page, Clut);
				State.Flags = (Polygon.Code & BattleObjectRawCode) != 0 ? FieldPolygonFlags::Raw : 0;
				if (Polygon.Role == EBattleObjectRole::Shadow)
				{
					State.Flags |= FieldPolygonFlags::BroadShadow;
				}
				uint32 LowU = 255, LowV = 255, HighU = 0, HighV = 0;
				for (int32 Corner = 0; Corner < Polygon.CornerCount; ++Corner)
				{
					const FMdlUv& Uv = Polygon.Uvs[static_cast<std::size_t>(Corner)];
					LowU = std::min<uint32>(LowU, Uv.U);
					LowV = std::min<uint32>(LowV, Uv.V);
					HighU = std::max<uint32>(HighU, Uv.U);
					HighV = std::max<uint32>(HighV, Uv.V);
				}
				State.TexelMin = PackBattleObjectTexel(LowU, LowV);
				State.TexelMax = PackBattleObjectTexel(HighU, HighV);
				Item.PageBlend = Page.Blend;
			}
			const auto ColorAt = [&Polygon](std::size_t Corner) { return PackBattleObjectColor(Polygon.Colors[Polygon.bGouraud ? Corner : 0]); };
			Draw.Colors.emplace_back(ColorAt(0), ColorAt(1), ColorAt(2), ColorAt(3));
		}

		FBattleObjectPolygon PartPolygon(const FBattleObjectsFrame& Objects, const FBattleFrameBlend* Blend, const FBattleObjectLink& Link)
		{
			const FBattleDrawnPolygon& Drawn = Objects.Polygons[Link.Index];
			const FViewMove& Move = AnchorMove(Blend, Blend != nullptr ? Blend->FirstPart + Drawn.Part : 0);
			const FBattleDrawnPart& Part = Objects.Parts[Drawn.Part];
			const FMdlPrimitive& Primitive = Part.Part->Primitives[Drawn.Number];
			const FMdlPrimitiveTraits& Traits = Primitive.Traits();
			FBattleObjectPolygon Polygon;
			Polygon.CornerCount = Traits.Corners;
			for (std::size_t Corner = 0; Corner < Traits.Corners; ++Corner)
			{
				Polygon.Corners[Corner] = BattleObjectPoint(Part.Matrix, Part.Part->Vertices[Primitive.Vertices[Corner]], Move);
			}
			if (Primitive.Type == EMdlPrimitiveType::EnvironmentMappedTriangle)
			{
				std::copy(Drawn.Texels.begin(), Drawn.Texels.end(), Polygon.Uvs.begin());
			}
			else
			{
				Polygon.Uvs = Primitive.Uvs;
			}
			Polygon.Colors = Drawn.Colors;
			Polygon.bGouraud = Traits.bGouraud;
			Polygon.bTextured = Traits.bTextured;
			Polygon.TexturePage = Part.Packets->Textures[Drawn.Number].TexturePage;
			Polygon.Clut = Part.Packets->Textures[Drawn.Number].Clut;
			Polygon.bPortRows = Part.bPortRows;
			Polygon.Code = Part.Packets->Packets[Drawn.Number].Code;
			// The gears' soles stand under the stage's floor: by depth it would hide them.
			Polygon.Role = Part.Slot == FBattleObjects::StageSlot ? EBattleObjectRole::Stage : EBattleObjectRole::Model;
			return Polygon;
		}

		FBattleObjectPolygon ShadowPolygon(const FBattleObjectsFrame& Objects, const FBattleFrameBlend* Blend, const FBattleObjectLink& Link)
		{
			using namespace BattleObjectShadow;
			const FBattleDrawnShadow& Shadow = Objects.Shadows[Link.Index];
			const FViewMove& Move = AnchorMove(Blend, Blend != nullptr ? Blend->FirstShadow + Link.Index : 0);
			FBattleObjectPolygon Polygon;
			Polygon.CornerCount = 4;
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				Polygon.Corners[Corner] = BattleObjectPoint(Shadow.Matrix, Shadow.Corners[Corner], Move);
			}
			Polygon.Uvs = {{{FirstTexel, FirstTexel}, {LastTexel, FirstTexel}, {FirstTexel, LastTexel}, {LastTexel, LastTexel}}};
			Polygon.Colors[0] = Shadow.Colour;
			Polygon.bTextured = true;
			Polygon.TexturePage = TexturePage;
			Polygon.Clut = Clut;
			Polygon.Code = Code;
			Polygon.Role = EBattleObjectRole::Shadow;
			return Polygon;
		}

		/** A cloth's triangle: its points in the world (where the blend puts them between frames) through the view. */
		FBattleObjectPolygon ClothPolygon(const FBattleObjectsFrame& Objects, const FBattleFrameBlend* Blend, const FBattleObjectLink& Link)
		{
			const FGearDrawnClothTriangle& Triangle = Objects.Cloths[Link.Index];
			const bool bBlended = Blend != nullptr && Link.Index < Blend->Cloths.size();
			const FAffine View = FAffine::From(Objects.View);
			FBattleObjectPolygon Polygon;
			for (std::size_t Corner = 0; Corner < 3; ++Corner)
			{
				const FGteVector& Point = Triangle.Points[Corner];
				const std::array<float, 3> World = bBlended
					? Blend->Cloths[Link.Index][Corner]
					: std::array<float, 3>{static_cast<float>(Point[0]), static_cast<float>(Point[1]), static_cast<float>(Point[2])};
				const std::array<float, 3> Turned = View.Turn(World);
				const std::array<float, 3> Moved =
					MoveViewPoint(ViewMove(Blend), {Turned[0] + View.T[0], Turned[1] + View.T[1], Turned[2] + View.T[2]});
				Polygon.Corners[Corner] = FFloat3(Moved[0], Moved[1], Moved[2]);
				Polygon.Uvs[Corner] = Triangle.Uvs[Corner];
				Polygon.Colors[Corner] = Triangle.Colors[Corner];
			}
			Polygon.bGouraud = true;
			Polygon.bTextured = true;
			Polygon.TexturePage = Triangle.TexturePage;
			Polygon.Clut = Triangle.Clut;
			Polygon.Code = GearClothCode;
			return Polygon;
		}

		/** A trail's quad: on the screen, a point at the projection's distance across and down from the centre; in the world, through the view. */
		FBattleObjectPolygon TrailPolygon(const FBattleShowFrame& Frame, const FBattleObjectsFrame& Objects, const FBattleFrameBlend* Blend,
			const FBattleObjectLink& Link)
		{
			using namespace BattleTrailQuad;
			const FBattleTrailQuad& Quad = Objects.Trails[Link.Index];
			FBattleObjectPolygon Polygon;
			Polygon.CornerCount = 4;
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				const FGteVector& At = Quad.Corners[Corner];
				if (Quad.Kind == 0)
				{
					const std::array<float, 3> Screen = MoveViewPoint(ViewMove(Blend),
						{static_cast<float>(At[0] - Frame.CentreX), static_cast<float>(At[1] - Frame.CentreY), static_cast<float>(Frame.ProjectionDistance)});
					Polygon.Corners[Corner] = FFloat3(Screen[0], Screen[1], Screen[2]);
				}
				else
				{
					Polygon.Corners[Corner] = BattleObjectPoint(Objects.View, At, ViewMove(Blend));
				}
			}
			Polygon.Uvs = {{{0, Row}, {0, Row}, {LastTexel, Row}, {LastTexel, Row}}};
			Polygon.Colors[0] = {Quad.Colour[0], Quad.Colour[1], Quad.Colour[2]};
			Polygon.bTextured = true;
			Polygon.TexturePage = TexturePage;
			Polygon.Clut = Clut;
			Polygon.Code = Quad.bSemiTransparent ? SemiTransparentCode : Code;
			Polygon.Role = EBattleObjectRole::OverModels;
			return Polygon;
		}
	}

	FBattleSurfaces::FBattleSurfaces(IScenePictures* InPacks, const FVram* InVram)
		: Packs(InPacks != nullptr && InVram != nullptr && InPacks->HasSurfaces() ? InPacks : nullptr), Vram(InVram)
	{
	}

	void FBattleSurfaces::Draw(const FBattleObjectsFrame& Objects, const FBattleDrawnPolygon& Polygon, FFieldSceneDraw& Into)
	{
		const FBattleDrawnPart& Model = Objects.Parts[Polygon.Part];
		FFieldScenePolygonState& State = Into.DynamicPolygons.back();
		if (Packs == nullptr || State.Texture == NoTextureView || Model.bPortRows) return;
		if (Parts.empty()) Parts.resize(Objects.Parts.size());
		std::optional<const FSurfacePictures::FPart*>& Part = Parts[Polygon.Part];
		if (!Part) Part = Packs->Surfaces().FindPart(BattleSurfacePart(*Model.Part, Model.Slot, Model.Bone));
		if (*Part == nullptr) return;
		const FSurfacePicture* Picture = FSurfacePictures::Find(**Part, Polygon.Number, State.Texture,
			[this](uint32 View) { return Packs->SurfacePageState(*Vram, View); });
		if (Picture == nullptr || !Drawn.Take(*Packs, Picture->File, Into)) return;
		const FMdlPrimitive& Primitive = Model.Part->Primitives[Polygon.Number];
		const std::size_t Count = Primitive.Traits().Corners == 4 ? QuadCorners : 3;
		for (std::size_t At = 0; At < Count; ++At)
		{
			const std::size_t Corner = static_cast<std::size_t>(QuadTriangleCorners[At]);
			Into.DynamicCorners[Into.DynamicCorners.size() - Count + At].TexCoord = SurfaceDrawing::TexelOf(*Picture, Model.Part->Vertices[Primitive.Vertices[Corner]]);
		}
		State.Texture = SurfaceDrawing::ViewOf(Picture->File);
		State.TexelMin = 0;
		State.TexelMax = SurfaceDrawing::LastTexel;
	}

	void AddBattleObjectLink(const FBattleShowFrame& Frame, const FBattleFrameBlend* Blend, const FBattleObjectLink& Link, bool bSceneryByDepth,
		FBattleSurfaces& Surfaces, FFieldSceneDraw& Draw, std::vector<FScenePolygonItem>& Items)
	{
		const FBattleObjectsFrame& Objects = *Frame.Objects;
		switch (Link.Kind)
		{
		case EBattleObjectDraw::Polygon:
			AddBattleObjectPolygon(PartPolygon(Objects, Blend, Link), bSceneryByDepth, Draw, Items);
			if (!Items.back().bSemiTransparent) Surfaces.Draw(Objects, Objects.Polygons[Link.Index], Draw);
			break;
		case EBattleObjectDraw::Shadow:
			AddBattleObjectPolygon(ShadowPolygon(Objects, Blend, Link), bSceneryByDepth, Draw, Items);
			break;
		case EBattleObjectDraw::Cloth:
			AddBattleObjectPolygon(ClothPolygon(Objects, Blend, Link), bSceneryByDepth, Draw, Items);
			break;
		case EBattleObjectDraw::Trail:
			AddBattleObjectPolygon(TrailPolygon(Frame, Objects, Blend, Link), bSceneryByDepth, Draw, Items);
			break;
		}
	}
}
