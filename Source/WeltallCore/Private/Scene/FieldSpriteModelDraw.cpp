#include "Scene/FieldDrawBuilder.h"
#include "Field/FieldSpriteModels.h"
#include "Graphics/SpriteDrawing.h"
#include "Graphics/TextureRegion.h"

namespace Weltall
{
	namespace
	{
		/** A four-point polygon as two triangles, both wound as the first. */
		constexpr int32 SpriteModelQuadCorners[QuadCorners] = {0, 1, 2, 1, 3, 2};
		constexpr int32 SpriteModelTriangleCorners[3] = {0, 1, 2};
		constexpr uint8 SpriteModelRawCode = 1;

		uint32 PackSpriteModelColor(const FMdlColor& Color)
		{
			return static_cast<uint32>(Color.R | Color.G << 8 | Color.B << 16);
		}

		std::array<float, 3> SpriteModelViewCorner(const FFieldSpriteModelsFrame& Frame, const FFieldSpriteModelPolygon& Polygon, int32 Corner)
		{
			return ViewPoint(Frame.Models[Polygon.Model].Matrix, Polygon.Corners[static_cast<std::size_t>(Corner)]);
		}

		FFloat3 SpriteModelVector(const std::array<float, 3>& Point)
		{
			return FFloat3(Point[0], Point[1], Point[2]);
		}

		/** The same polygon of the same child in the tick before, unless its sprite jumped. */
		const FFieldSpriteModelPolygon* SpriteModelPolygonBefore(const FFieldSpriteModelPolygon& Polygon, const FFieldSpriteModelsFrame& Latest,
			const FFieldFrame* Previous)
		{
			if (Previous == nullptr)
			{
				return nullptr;
			}
			for (const FFieldSpriteModelPolygon& Before : Previous->SpriteModels.Polygons)
			{
				if (Before.BlendKey == Polygon.BlendKey)
				{
					const bool bNear = IsNearInWorld(Previous->SpriteModels.Models[Before.Model].World, Latest.Models[Polygon.Model].World, FieldJumpDistance);
					return bNear && Before.CornerCount == Polygon.CornerCount ? &Before : nullptr;
				}
			}
			return nullptr;
		}
	}

	void AddFieldSpriteModels(const FFieldFrame& Latest, const FFieldFrame* Previous, const FViewBlend& Views, const FFieldSceneMesh& Mesh,
		FFieldSceneDraw& Draw)
	{
		const uint32 Identity = Mesh.ViewSpaceObject();
		const FFieldSpriteModelsFrame& Models = Latest.SpriteModels;
		for (const FFieldSpriteModelPolygon& Polygon : Models.Polygons)
		{
			if (!Polygon.bDrawn)
			{
				Draw.SpriteModelCorners.push_back(FFieldSceneDraw::NoRedirect);
				continue;
			}
			Draw.SpriteModelCorners.push_back(static_cast<uint32>(Draw.DynamicCorners.size()));
			const FFieldSpriteModelPolygon* Before = SpriteModelPolygonBefore(Polygon, Models, Previous);
			const uint32 Dynamic = Mesh.Polygons() + static_cast<uint32>(Draw.DynamicPolygons.size());
			const std::span<const int32> Corners = Polygon.CornerCount == 4 ? std::span<const int32>(SpriteModelQuadCorners) : std::span<const int32>(SpriteModelTriangleCorners);
			uint32 LowU = 255, LowV = 255, HighU = 0, HighV = 0;
			for (const int32 Corner : Corners)
			{
				const FFloat3 Now = SpriteModelVector(SpriteModelViewCorner(Models, Polygon, Corner));
				const FMdlUv& Uv = Polygon.Uvs[static_cast<std::size_t>(Corner)];
				FFieldSceneCorner& Out = Draw.DynamicCorners.emplace_back();
				Out.Position = Before != nullptr ? Lerp(SpriteModelVector(Views.Carry.Place(SpriteModelViewCorner(Previous->SpriteModels, *Before, Corner))), Now, Views.Alpha) : Now;
				Out.TexCoord = FFloat2(Uv.U, Uv.V);
				Out.Polygon = Dynamic;
				Out.Object = Identity;
				Out.Corner = MdlPrimitiveTraits(Polygon.Type).bGouraud ? static_cast<uint32>(Corner) : 0;
				LowU = std::min<uint32>(LowU, Uv.U);
				LowV = std::min<uint32>(LowV, Uv.V);
				HighU = std::max<uint32>(HighU, Uv.U);
				HighV = std::max<uint32>(HighV, Uv.V);
			}
			FFieldScenePolygonState& State = Draw.DynamicPolygons.emplace_back();
			State.Texture = NoTextureView;
			if (MdlPrimitiveTraits(Polygon.Type).bTextured)
			{
				State.Texture = PackTextureView(FTexturePage::FromAttribute(Polygon.TexturePage), FClutPosition::FromAttribute(Polygon.Clut));
				State.Flags = (Polygon.Code & SpriteModelRawCode) != 0 ? FieldPolygonFlags::Raw : 0;
				State.TexelMin = LowU | LowV << 8;
				State.TexelMax = HighU | HighV << 8;
			}
			const uint32 Flags = Polygon.bFogged ? FieldColorFlags::Modulated : 0;
			Draw.Colors.emplace_back(PackSpriteModelColor(Polygon.Colors[0]) | Flags, PackSpriteModelColor(Polygon.Colors[1]), PackSpriteModelColor(Polygon.Colors[2]),
				PackSpriteModelColor(Polygon.Colors[3]));
		}
	}
}
