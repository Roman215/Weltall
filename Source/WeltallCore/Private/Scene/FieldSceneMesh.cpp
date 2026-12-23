#include "Field/FieldTextureRegions.h"
#include "Graphics/Texture.h"
#include "Graphics/TextureRegion.h"
#include "Scene/FieldDrawBuilder.h"
#include "Scene/FieldSurfaces.h"
#include "Scene/SurfaceDrawing.h"

namespace Weltall
{
	namespace
	{
		/** A four-point polygon as two triangles, both wound as the first. */
		constexpr int32 QuadTriangles[2][3] = {{0, 1, 2}, {1, 3, 2}};

		uint32 PackTexel(uint32 U, uint32 V)
		{
			return U | V << 8;
		}

		uint32 PackColor(const FMdlColor& Color)
		{
			return static_cast<uint32>(Color.R | Color.G << 8 | Color.B << 16);
		}
	}

	FFieldSceneMesh::FFieldSceneMesh(const FFieldScene& Scene)
	{
		AddScenery(Scene);
		PolygonCorners.push_back(static_cast<uint32>(CornerData.size()));
		Regions = FieldSceneryTextureRegions(Scene);
	}

	FFieldSceneMesh::FFieldSceneMesh(const FFieldScene& Scene, std::span<const FFieldGearLayoutItem> Gears, uint32 GearLayout,
		std::span<const FTextureRegion> SpriteSheets)
		: GearRevision(GearLayout)
	{
		AddScenery(Scene);
		AddGears(Gears);
		PolygonCorners.push_back(static_cast<uint32>(CornerData.size()));
		Regions = FieldSceneryTextureRegions(Scene);
		Regions.insert(Regions.end(), SpriteSheets.begin(), SpriteSheets.end());
		std::vector<FTextureRegion> GearFootprints;
		for (std::size_t Index = SceneryPolygons; Index < PolygonData.size(); ++Index)
		{
			const FFieldScenePolygonState& State = PolygonData[Index];
			if (State.Texture == NoTextureView || (State.Flags & FieldPolygonFlags::Window) != 0) continue;
			GearFootprints.push_back(TextureRegionBetween(State.Texture, static_cast<uint8>(State.TexelMin), static_cast<uint8>(State.TexelMin >> 8),
				static_cast<uint8>(State.TexelMax), static_cast<uint8>(State.TexelMax >> 8)));
		}
		const std::vector<FTextureRegion> Gear = MergeTextureRegions(std::move(GearFootprints));
		Regions.insert(Regions.end(), Gear.begin(), Gear.end());
	}

	void FFieldSceneMesh::AddScenery(const FFieldScene& Scene)
	{
		SceneryPolygons = static_cast<uint32>(Scene.Polygons.size());
		GearObjectRow = static_cast<uint32>(Scene.Objects.size()) + 1;
		PolygonData.resize(Scene.Polygons.size());
		PolygonCorners.reserve(Scene.Polygons.size() + 1);
		for (uint32 Index = 0; Index < Scene.Polygons.size(); ++Index)
		{
			const FFieldScenePolygon& Polygon = Scene.Polygons[Index];
			const FMdlPrimitive& Primitive = Scene.PrimitiveOf(Polygon);
			const FMdlPart& Part = Scene.PartOf(Scene.Objects[Polygon.Object]);
			const FMdlPrimitiveTraits& Traits = Primitive.Traits();
			PolygonCorners.push_back(static_cast<uint32>(CornerData.size()));
			bool bJoined = false;
			for (int32 Triangle = 0; Triangle < (Traits.Corners == 4 ? 2 : 1); ++Triangle)
			{
				for (const int32 Corner : QuadTriangles[Triangle])
				{
					const uint16 Number = Primitive.Vertices[static_cast<std::size_t>(Corner)];
					const FGteVector& Vertex = Part.Vertices[Number];
					const FMdlUv& Uv = Primitive.Uvs[static_cast<std::size_t>(Corner)];
					FFieldSceneCorner& Out = CornerData.emplace_back();
					Out.Position = FFloat3(Vertex[0], Vertex[1], Vertex[2]);
					Out.TexCoord = FFloat2(Uv.U, Uv.V);
					Out.Polygon = Index;
					Out.Object = Polygon.Object;
					Out.Corner = Traits.bGouraud ? static_cast<uint32>(Corner) : 0;
					if (const FFieldSceneJoin* Join = Scene.JoinOf(Polygon.Object, Number))
					{
						Out.Position = FFloat3(Join->Point);
						Out.Object = Join->Anchor;
						bJoined = true;
					}
				}
			}
			if (bJoined)
			{
				JoinedPolygonList.push_back(Index);
			}
			FFieldScenePolygonState& State = PolygonData[Index];
			State.Texture = NoTextureView;
			if (Traits.bTextured)
			{
				State.Texture = PackTextureView(Polygon.Page, Polygon.Clut);
				State.Flags = Primitive.IsRawTexture() ? FieldPolygonFlags::Raw : 0;
				uint32 LowU = 255, LowV = 255, HighU = 0, HighV = 0;
				for (int32 Corner = 0; Corner < Traits.Corners; ++Corner)
				{
					const FMdlUv& Uv = Primitive.Uvs[static_cast<std::size_t>(Corner)];
					LowU = std::min<uint32>(LowU, Uv.U);
					LowV = std::min<uint32>(LowV, Uv.V);
					HighU = std::max<uint32>(HighU, Uv.U);
					HighV = std::max<uint32>(HighV, Uv.V);
				}
				State.TexelMin = PackTexel(LowU, LowV);
				State.TexelMax = PackTexel(HighU, HighV);
			}
		}
	}

	void FFieldSceneMesh::DrawSurfaces(const FFieldScene& Scene, const FFieldSurfaces& Surfaces)
	{
		for (const FFieldSurfaces::FPolygon& Drawn : Surfaces.Polygons())
		{
			const FFieldScenePolygon& Polygon = Scene.Polygons[Drawn.Index];
			const FMdlPrimitive& Primitive = Scene.PrimitiveOf(Polygon);
			const FMdlPart& Part = Scene.PartOf(Scene.Objects[Polygon.Object]);
			for (uint32 At = 0; At < CornerCount(Drawn.Index); ++At)
			{
				const std::size_t Corner = static_cast<std::size_t>(QuadTriangles[At / 3][At % 3]);
				CornerData[FirstCorner(Drawn.Index) + At].TexCoord = SurfaceDrawing::TexelOf(Drawn.Picture, Part.Vertices[Primitive.Vertices[Corner]]);
			}
			FFieldScenePolygonState& State = PolygonData[Drawn.Index];
			State.Texture = SurfaceDrawing::ViewOf(Drawn.Picture.File);
			State.TexelMin = 0;
			State.TexelMax = SurfaceDrawing::LastTexel;
		}
		SurfacePictures.assign(Surfaces.Pictures().begin(), Surfaces.Pictures().end());
	}

	void BuildFieldSceneDraw(const FFieldScene& Scene, const FFieldSceneFrame& Frame, const FFieldView& View,
		const FFieldSceneMesh& Mesh, const FFieldRenderOptions& Options, FFieldSceneDraw& Draw)
	{
		Draw.Objects.clear();
		Draw.FirstSpriteRow = std::numeric_limits<int32>::max();
		Draw.TickDepth = FFloat4(0.0f, 0.0f, 1.0f, 0.0f);
		Draw.PictureStretch.bStaged = false;
		for (const FFieldObjectView& Object : Frame.Objects)
		{
			for (std::size_t Row = 0; Row < 3; ++Row)
			{
				const auto& Entries = Object.Exact.M[Row];
				Draw.Objects.emplace_back(Entries[0], Entries[1], Entries[2], Object.Exact.T[Row]);
			}
		}
		Draw.Colors.clear();
		for (const FFieldPolygonView& Polygon : Frame.Polygons)
		{
			Draw.Colors.emplace_back(PackColor(Polygon.Colors[0]), PackColor(Polygon.Colors[1]), PackColor(Polygon.Colors[2]), PackColor(Polygon.Colors[3]));
		}
		Draw.DynamicCorners.clear();
		Draw.DynamicPolygons.clear();
		Draw.SpriteCells.clear();
		Draw.Pictures.clear();
		Draw.Order.clear();
		Draw.Runs.clear();
		FFieldDrawBuilder Builder(Scene, Frame, {}, {}, {}, Mesh, Draw);
		if (Options.Sorting != EFieldSorting::PaintersOrder)
		{
			Builder.DepthBuffer(Options.Sorting == EFieldSorting::DepthBufferWithScenery);
		}
		else
		{
			Builder.PaintersOrder();
		}
		const FMdlColor& Background = Scene.State.BackgroundColor;
		Draw.Background = SceneColor(FilledChannel(Background.R), FilledChannel(Background.G), FilledChannel(Background.B));
		Draw.ProjectionDistance = View.ProjectionDistance;
		Draw.Filter = Options.Filter;
		Draw.SpriteFilter = Options.SpriteFilter;
		Draw.AntiAliasing = Options.AntiAliasing;
		Draw.bDepthBuffer = Options.Sorting != EFieldSorting::PaintersOrder;
	}
}
