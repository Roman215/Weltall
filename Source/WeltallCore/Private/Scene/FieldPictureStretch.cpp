#include "Scene/FieldDrawBuilder.h"
#include "Field/FieldScene.h"
#include "Graphics/Gte.h"

#include <algorithm>

namespace Weltall
{
	namespace
	{
		/** The original's 320 x 224 screen as the target shows it, and the widest a picture's scene is drawn. */
		constexpr float PictureScreenAspect = 320.0f / 224.0f;
		constexpr float PictureWidestAspect = 21.0f / 9.0f;

		/** Every corner of [First, First + Count) moves by Anchor. */
		void AnchorCorners(FFieldPictureStretch& Stretch, uint32 First, uint32 Count, const FFloat3& Anchor)
		{
			for (uint32 Corner = First; Corner < First + Count; ++Corner)
			{
				Stretch.CornerAnchors[Corner] = Anchor;
				Stretch.CornerMoves[Corner] = 1;
			}
		}
	}

	void AddFieldPictureStretch(const FFieldScene& Scene, const FFieldFrame& Latest, const FFieldFrame* Previous,
		const FViewBlend& Views, const FFieldSceneMesh& Mesh, FFieldSceneDraw& Draw)
	{
		FFieldPictureStretch& Stretch = Draw.PictureStretch;
		Stretch.Pictures.clear();
		Stretch.ObjectAnchors.clear();
		Stretch.CornerAnchors.clear();
		Stretch.CornerMoves.clear();
		Stretch.bStaged = std::any_of(Scene.Objects.begin(), Scene.Objects.end(), [](const FFieldSceneObject& Object) { return Object.bPicture; });
		if (!Stretch.bStaged)
		{
			return;
		}
		Stretch.ObjectAnchors.assign(Draw.Objects.size() / 3, FFieldPictureStretch::NoAnchor);
		for (std::size_t Object = 0; Object < Scene.Objects.size(); ++Object)
		{
			if (Scene.Objects[Object].bPicture)
			{
				Stretch.Pictures.push_back(static_cast<int32>(Object));
			}
			else
			{
				Stretch.ObjectAnchors[Object] = static_cast<int32>(Object);
			}
		}
		const std::vector<FFieldGearLayoutItem>& Items = Latest.Gears.Items;
		const uint32 FirstGear = Mesh.FirstGearObject();
		// A gear's objects move together, by its first: its floor shadow, which lies under the model.
		const auto LeadOf = [&Items](int32 Slot)
		{ return static_cast<std::size_t>(std::find_if(Items.begin(), Items.end(), [Slot](const FFieldGearLayoutItem& Item) { return Item.Slot == Slot; }) - Items.begin()); };
		if (Draw.bGearsDrawn)
		{
			for (std::size_t Object = 0; Object < Items.size() && FirstGear + Object < Stretch.ObjectAnchors.size(); ++Object)
			{
				Stretch.ObjectAnchors[FirstGear + Object] = static_cast<int32>(FirstGear + LeadOf(Items[Object].Slot));
			}
		}

		Stretch.CornerAnchors.resize(Draw.DynamicCorners.size());
		Stretch.CornerMoves.resize(Draw.DynamicCorners.size());
		// The characters' quads come first, each by its character's origin as drawn.
		for (uint32 Quad = 0; Quad < Latest.Quads.size(); ++Quad)
		{
			const FFieldCharacterView& Character = Latest.Characters[Latest.Quads[Quad].Character];
			const FFloat3 Anchor = Character.bOnFloor ? FFloat3(Character.Origin) + FieldCharacterOffset(Character, Previous, Views) : FFloat3();
			AnchorCorners(Stretch, Quad * QuadCorners, QuadCorners, Anchor);
		}
		// A particle by its own middle.
		for (uint32 Particle = 0; Particle < Latest.Particles.size(); ++Particle)
		{
			const uint32 First = Draw.ParticleCorners + Particle * QuadCorners;
			FFloat3 Middle;
			for (uint32 Corner = First; Corner < First + QuadCorners; ++Corner)
			{
				Middle += Draw.DynamicCorners[Corner].Position / static_cast<float>(QuadCorners);
			}
			AnchorCorners(Stretch, First, QuadCorners, Middle);
		}
		// A child's model by its origin.
		const FFieldSpriteModelsFrame& Models = Latest.SpriteModels;
		for (std::size_t Polygon = 0; Polygon < Draw.SpriteModelCorners.size(); ++Polygon)
		{
			const uint32 First = Draw.SpriteModelCorners[Polygon];
			if (First == FFieldSceneDraw::NoRedirect)
			{
				continue;
			}
			const FFieldSpriteModelPolygon& Drawn = Models.Polygons[Polygon];
			AnchorCorners(Stretch, First, Drawn.CornerCount == 4 ? QuadCorners : 3, FFloat3(ViewPoint(Models.Models[Drawn.Model].Matrix, {0, 0, 0})));
		}
		// A cloth by its gear's place in the world, which its corners lie in.
		if (Draw.bGearsDrawn)
		{
			const uint32 FirstCloth = Draw.FirstClothCorner - Mesh.Corners();
			for (uint32 Triangle = 0; Triangle < Latest.Gears.Cloths.size(); ++Triangle)
			{
				const std::size_t Lead = LeadOf(Latest.Gears.Cloths[Triangle].Slot);
				if (Lead < Latest.Gears.Objects.size())
				{
					const std::array<int32, 3>& World = Latest.Gears.Objects[Lead].World;
					AnchorCorners(Stretch, FirstCloth + 3 * Triangle, 3, FFloat3(static_cast<float>(World[0]), static_cast<float>(World[1]), static_cast<float>(World[2])));
				}
			}
		}
	}

	float FieldPictureStretchFactor(int32 Width, int32 Height)
	{
		if (Height <= 0)
		{
			return 1.0f;
		}
		const float Aspect = static_cast<float>(Width) / static_cast<float>(Height);
		return std::max(std::min(Aspect, PictureWidestAspect) / PictureScreenAspect, 1.0f);
	}

	FDisplayRect FieldPictureArea(int32 Width, int32 Height)
	{
		const int32 Widest = RoundToInt(static_cast<float>(Height) * PictureWidestAspect);
		if (Width <= Widest)
		{
			return {0, 0, Width, Height};
		}
		return {(Width - Widest) / 2, 0, Widest, Height};
	}

	bool StretchFieldPictureScene(const FFieldSceneDraw& Draw, float Factor, std::vector<FFloat4>& Objects, std::vector<FFieldSceneCorner>& Corners)
	{
		const FFieldPictureStretch& Stretch = Draw.PictureStretch;
		if (!Stretch.bStaged || Factor <= 1.0f || Stretch.ObjectAnchors.size() * 3 != Draw.Objects.size() || Stretch.CornerMoves.size() != Draw.DynamicCorners.size())
		{
			return false;
		}
		Objects = Draw.Objects;
		Corners = Draw.DynamicCorners;
		const float Further = Factor - 1.0f;
		// A picture's first row gives its points' place across the view: scaled, they are drawn as far across again.
		for (const int32 Picture : Stretch.Pictures)
		{
			Objects[3 * static_cast<std::size_t>(Picture)] *= Factor;
		}
		for (std::size_t Object = 0; Object < Stretch.ObjectAnchors.size(); ++Object)
		{
			const int32 Anchor = Stretch.ObjectAnchors[Object];
			if (Anchor != FFieldPictureStretch::NoAnchor)
			{
				Objects[3 * Object].W += Further * Draw.Objects[3 * static_cast<std::size_t>(Anchor)].W;
			}
		}
		for (std::size_t Corner = 0; Corner < Corners.size(); ++Corner)
		{
			if (Stretch.CornerMoves[Corner] == 0)
			{
				continue;
			}
			// Moved along its object's first row, so that only its place across the view changes, by its anchor's place there.
			const FFloat4& Across = Draw.Objects[3 * static_cast<std::size_t>(Corners[Corner].Object)];
			const FFloat3 Axis(Across.X, Across.Y, Across.Z);
			const float Length = Axis.LengthSquared();
			if (Length > 0.0f)
			{
				const float AnchorX = Dot(Axis, Stretch.CornerAnchors[Corner]) + Across.W;
				Corners[Corner].Position += Axis * (Further * AnchorX / Length);
			}
		}
		return true;
	}
}
