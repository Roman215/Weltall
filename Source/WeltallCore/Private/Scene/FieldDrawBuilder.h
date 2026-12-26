#pragma once

#include "Field/FieldFrame.h"
#include "Graphics/TexelKinds.h"
#include "Scene/FieldSceneDraw.h"

#include <array>
#include <span>

namespace Weltall
{
	inline constexpr int32 NoIndex = -1;

	/** The corners a quad is drawn with in the dynamic corners: two triangles, 0-1-2 and 1-3-2. */
	inline constexpr uint32 QuadCorners = 6;
	inline constexpr int32 QuadTriangleCorners[QuadCorners] = {0, 1, 2, 1, 3, 2};

	/** Moved further than this between ticks (whole world units, along any axis), a thing jumped: it is not drawn in between. */
	inline constexpr int32 FieldJumpDistance = 256;

	/** A colour as the scene's shaders take one. */
	constexpr FFloat3 SceneColor(uint8 Red, uint8 Green, uint8 Blue)
	{
		return {static_cast<float>(Red) / 255.0f, static_cast<float>(Green) / 255.0f, static_cast<float>(Blue) / 255.0f};
	}

	/** Whether two places in the world lie within Limit of each other along every axis. */
	bool IsNearInWorld(const std::array<int32, 3>& A, const std::array<int32, 3>& B, int32 Limit);

	/** A model's matrix as three rows, Alpha of the way from one tick's to the next: each column's direction and length, and the translation. */
	void AddBlendedFieldObject(std::vector<FFloat4>& Objects, const FGteMatrix& From, const FGteMatrix& To, float Alpha);
	/** The same for matrices kept as real numbers. */
	void AddBlendedFieldObject(std::vector<FFloat4>& Objects, const FAffine& From, const FAffine& To, float Alpha);

	/**
	 * Lays a field frame's corners out in drawing order, in runs of one state: the scenery's polygons,
	 * the characters' quads, the particles, the panorama and the gears' polygons, in the original's
	 * painter's order or against a depth buffer. Given what the frame is drawn from (TexelKinds), the
	 * polygons without a hole are marked, a semi-transparent polygon's pass that has no texels to draw is
	 * left out, and a polygon with only one kind of texel joins its neighbours as an opaque one does.
	 */
	class FFieldDrawBuilder
	{
	public:
		FFieldDrawBuilder(const FFieldScene& InScene, const FFieldSceneFrame& InFrame, std::span<const FFieldCharacterView> InCharacters,
			std::span<const FFieldCharacterQuad> InQuads, std::span<const FFieldParticleQuad> InParticles, const FFieldSceneMesh& InMesh,
			FFieldSceneDraw& InDraw, const FFieldGearsFrame* InGears = nullptr, const FFieldSpriteModelsFrame* InSpriteModels = nullptr,
			FTexelKindCache* InTexelKinds = nullptr)
			: Scene(InScene), Frame(InFrame), Characters(InCharacters), Quads(InQuads), Particles(InParticles), Mesh(InMesh), Draw(InDraw), Gears(InGears),
			  SpriteModels(InSpriteModels), TexelKinds(InTexelKinds)
		{
		}

		/** Everything in the order given, as the GPU draws it. */
		void PaintersOrder(std::span<const FFieldDrawItem> Order);
		/** The scenery alone, in the frame's own order. */
		void PaintersOrder();

		/**
		 * The painter's order, but where the characters' sprites and the 3D models (the gears, the children's models)
		 * are: their opaque texels mark the pixels they cover, and there alone the depth decides where it differs clearly
		 * from theirs (a sprite's: the entry the field sorts it in; a model's: its own): what the order draws before one
		 * hides it only when nearer than that by the margin, what it draws after covers it unless farther by as much.
		 * Elsewhere the scenery is exactly as the original draws it, unless bSceneryByDepth: then the scenery's polygons
		 * are sorted by depth too, the order deciding only within the decals' margin of the nearest surface.
		 */
		void DepthBuffer(std::span<const FFieldDrawItem> Order, bool bSceneryByDepth = false);
		void DepthBuffer(bool bSceneryByDepth = false);

	private:
		static constexpr uint32 NoMeshPolygon = 0xFFFFFFFF;

		struct FItem
		{
			uint32 FirstCorner = 0;
			uint32 CornerCount = 0;
			bool bSemiTransparent = false;
			bool bTextured = false;
			bool bBackground = false;
			/** A quad of a character's sprite, or of its shadow lying on its floor (a gear's floor shadow too). */
			bool bSprite = false;
			bool bShadow = false;
			/** A polygon of a 3D model standing at its own depth: a gear's (not its floor shadow) or cloth triangle, a child's model's. */
			bool bModel = false;
			/** A polygon of the scenery's placed models (not the background's). */
			bool bScenery = false;
			EBlendMode PageBlend = EBlendMode::Average;
			/** The depth rule its runs follow (DepthBuffer's). */
			EFieldDepthRule Rule = EFieldDepthRule::Entry;
			/** A textured polygon's kinds of texel (TexelKinds), Any where they are not known. */
			uint8 Kinds = TexelKinds::Any;
			/** The mesh's polygon it draws from the mesh's own corners; none for one of dynamic corners. */
			uint32 MeshPolygon = NoMeshPolygon;
		};

		/** Whether it has texels drawn opaque, which a prepass can take the depth of: any but a wholly blended polygon's. */
		static bool HasOpaqueTexels(const FItem& Item) { return (Item.bTextured && (Item.Kinds & TexelKinds::Plain) != 0) || !Item.bSemiTransparent; }
		/** Whether it has texels that blend: a semi-transparent polygon's, but where its texture has none. */
		static bool HasBlendedTexels(const FItem& Item) { return Item.bSemiTransparent && (!Item.bTextured || (Item.Kinds & TexelKinds::SemiTransparent) != 0); }
		/** The pass that draws its opaque texels: all of a polygon's that has no blended ones. */
		static EFieldPass PlainPass(const FItem& Item) { return HasBlendedTexels(Item) ? EFieldPass::PlainTexels : EFieldPass::Opaque; }
		/** Whether one pass draws every texel it reads. */
		static bool IsSolid(const FItem& Item)
		{
			return !Item.bTextured || ((Item.Kinds & TexelKinds::Transparent) == 0 && HasOpaqueTexels(Item) != HasBlendedTexels(Item));
		}
		/** Whether it marks the pixels of its opaque texels, sorted there by depth: a sprite, or a model with any. */
		static bool IsMarking(const FItem& Item) { return Item.bSprite || (Item.bModel && HasOpaqueTexels(Item)); }

		FItem Describe(const FFieldDrawItem& Item) const;
		/** The item before its texels are known. */
		FItem DescribeShape(const FFieldDrawItem& Item) const;
		/** Finds the kinds of texel a textured item's polygons draw, where what they are drawn from is given. */
		void FindTexels(FItem& Item) const;
		/** A gear's polygon or cloth triangle; none of its corners when the gears are not drawn. */
		FItem DescribeGear(const FFieldDrawItem& Item) const;
		/** A polygon of a child's model. */
		FItem DescribeSpriteModel(const FFieldDrawItem& Item) const;
		template <typename TItems>
		void Painters(const TItems& Items);
		template <typename TItems>
		void Depth(const TItems& Items, bool bSceneryByDepth);
		/** The item as DepthBuffer draws it: described, with the depth rule its runs follow. */
		FItem DescribeForDepth(const FFieldDrawItem& Item, bool bSceneryByDepth) const;
		uint32 Add(const FItem& Item, EFieldPass Pass, EBlendMode Blend, EFieldRunDepth Depth, bool bDepthWrite, bool bJoinable, bool bWhole = false);
		void AddLayered(const FItem& Item, EBlendMode UntexturedBlend, EFieldRunDepth Depth, bool bDepthWrite);

		const FFieldScene& Scene;
		const FFieldSceneFrame& Frame;
		std::span<const FFieldCharacterView> Characters;
		std::span<const FFieldCharacterQuad> Quads;
		std::span<const FFieldParticleQuad> Particles;
		const FFieldSceneMesh& Mesh;
		FFieldSceneDraw& Draw;
		const FFieldGearsFrame* Gears;
		const FFieldSpriteModelsFrame* SpriteModels;
		FTexelKindCache* TexelKinds;
	};

	// What follows is laid out in the latest tick's view space, the tick before's things carried into it (FViewBlend): the
	// whole frame is moved to the view between the two once it is all there.

	/** How far a character's quads are drawn from where the latest tick put them: back toward the tick before's place by 1 - Alpha. */
	FFloat3 FieldCharacterOffset(const FFieldCharacterView& Character, const FFieldFrame* Previous, const FViewBlend& Views);

	/**
	 * The characters' quads as dynamic corners, their states and colours, each moved back toward the tick before's place by
	 * 1 - Alpha; with Packs, a texture pack's whole pictures in place of theirs (FSpriteFrameDrawer).
	 */
	void AddFieldCharacterQuads(const FFieldFrame& Latest, const FFieldFrame* Previous, const FViewBlend& Views,
		const FFieldSceneMesh& Mesh, FFieldSceneDraw& Draw, IScenePictures* Packs, const FVram* SpriteVram);

	/** The particles' quads as dynamic corners, their states and colours, each drawn between its two ticks' corners and colours. */
	void AddFieldParticleQuads(const FFieldFrame& Latest, const FFieldFrame* Previous, const FViewBlend& Views,
		const FFieldSceneMesh& Mesh, FFieldSceneDraw& Draw);

	/**
	 * The polygons the children's models draw, as dynamic corners in view space: each drawn between its two
	 * ticks' corners when the same child's polygon was drawn in the tick before and its sprite did not jump.
	 */
	void AddFieldSpriteModels(const FFieldFrame& Latest, const FFieldFrame* Previous, const FViewBlend& Views,
		const FFieldSceneMesh& Mesh, FFieldSceneDraw& Draw);

	/**
	 * The polygons of models whose vertices a MIMe animation moves (drawn between the two ticks'
	 * vertices) or whose texels the scripts scroll, as dynamic corners in their models' spaces, the
	 * mesh's corners redirected to them. A scrolled model keeps the scene's joins that hold.
	 */
	void AddFieldChangedModels(const FFieldScene& Scene, const FFieldFrame& Latest, const FFieldFrame* Previous, float Alpha,
		const FFieldSceneMesh& Mesh, FFieldSceneDraw& Draw);

	/**
	 * The scenery's joined polygons whose joins do not all hold in the frame drawn (a model moved from where the map
	 * built it: a door swung open), as dynamic corners: each corner its own model's again unless its own join holds.
	 */
	void AddFieldReleasedJoins(const FFieldScene& Scene, const FFieldFrame& Latest, const FFieldFrame* Previous, const FFieldSceneMesh& Mesh,
		FFieldSceneDraw& Draw);

	/**
	 * The panorama's packets as dynamic corners far behind everything the field draws, where they cover
	 * the screen as the packets say: across the original's screen and on past it for wider views, turned
	 * and moved Alpha of the way from the tick before's place.
	 */
	void AddFieldBackdrop(const FFieldFrame& Latest, const FFieldFrame* Previous, const FViewBlend& Views,
		const FFieldSceneMesh& Mesh, FFieldSceneDraw& Draw);

	/**
	 * What a frame of a scene staged before a picture stretches and moves (FFieldPictureStretch), once every object's rows and
	 * dynamic corner is in Draw: the scene's pictures, every other object by its own place (a gear's by its floor shadow's),
	 * and the corners drawn in view space by their character's origin, their particle's middle or their child's model's
	 * origin, a cloth's by its gear's place. Nothing for a scene without a picture.
	 */
	void AddFieldPictureStretch(const FFieldScene& Scene, const FFieldFrame& Latest, const FFieldFrame* Previous,
		const FViewBlend& Views, const FFieldSceneMesh& Mesh, FFieldSceneDraw& Draw);
}
