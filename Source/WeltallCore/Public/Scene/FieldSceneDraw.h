#pragma once

#include "Field/FieldBackdrop.h"
#include "Field/FieldRenderOptions.h"
#include "Field/FieldSceneFrame.h"
#include "Graphics/AffineBlend.h"
#include "Graphics/FloatVectors.h"
#include "Graphics/TextureRegion.h"
#include "Presentation/GameScreen.h"
#include "Presentation/ScreenLayout.h"
#include "Scene/ScenePictures.h"

#include <algorithm>
#include <limits>
#include <span>
#include <vector>

namespace Weltall
{
	class FFieldSurfaces;
	class FTexelKindCache;
	struct FFieldFrame;
	struct FFieldGearLayoutItem;

	/** The passes of the field-scene shader: which of a polygon's texels one draws (FFieldDrawRun::Pass). */
	enum class EFieldPass : uint8
	{
		Opaque = 0,
		PlainTexels = 1,
		SemiTransparentTexels = 2,
		BlendAll = 3,
	};

	/** Flags of FFieldScenePolygonState; the values match FieldSceneTypes.ush. */
	namespace FieldPolygonFlags
	{
		inline constexpr uint32 Raw = 1;
		/** Pixel art of the characters and effects, filtered as the sprites are. */
		inline constexpr uint32 Sprite = 4;
		/**
		 * Its texels wrap within a texture window, as a draw mode sets one: its polygon state's TexelMin holds the window's
		 * offset and TexelMax the bits of a texel coordinate the window replaces (as the texel packs: u, then v).
		 */
		inline constexpr uint32 Window = 8;
		/** A gear's floor shadow, broader than a character's: the ground under it may rise further before what stands there hides it. */
		inline constexpr uint32 BroadShadow = 16;
		/** Drawn only where its corners wind clockwise on the screen as they are drawn: a triangle facing away is given no area. */
		inline constexpr uint32 OneSided = 32;
		/**
		 * It draws a whole surface's picture (FDrawnPicture::FirstSurfaceView) that fades into the distance: its polygon state's
		 * TexelMin holds the fog's colour (red in the low byte), and in the top one its level, of 32.
		 */
		inline constexpr uint32 Fogged = 64;
		/**
		 * From this bit, a sprite's or particle's ordering-table entry plus one: against the depth buffer
		 * it stands at the far edge of that entry, all its quads alike, so it sorts against the others of
		 * its kind as the field sorts them and against the scenery by the scenery's own depth.
		 */
		inline constexpr uint32 EntryShift = 8;

		/** The flags that stand a polygon at its ordering-table entry's depth. */
		constexpr uint32 AtEntry(int32 OtIndex)
		{
			return static_cast<uint32>(std::clamp(OtIndex, 0, 0xFFFFFF - 1) + 1) << EntryShift;
		}
	}

	/** Flags in the top byte of a polygon's first colour, for what changes from frame to frame; the values match FieldSceneTypes.ush. */
	namespace FieldColorFlags
	{
		/** Its texels are modulated by its colour even when its packet draws them raw (depth-cued in fog). */
		inline constexpr uint32 Modulated = 1u << 24;
	}

	/** A polygon's four corners' colours, red in the low byte. */
	struct FSceneColors
	{
		uint32 Corners[4] = {};

		constexpr FSceneColors() = default;
		constexpr FSceneColors(uint32 First, uint32 Second, uint32 Third, uint32 Fourth) : Corners{First, Second, Third, Fourth} {}

		constexpr bool operator==(const FSceneColors&) const = default;
	};

	/**
	 * A corner as the field-scene shader reads it; the layout matches FFieldCorner in FieldSceneTypes.ush, on Vulkan too
	 * (whose buffer layout puts the texel coordinates on 8 bytes: Polygon keeps them there).
	 */
	struct FFieldSceneCorner
	{
		FFloat3 Position;
		uint32 Polygon = 0;
		FFloat2 TexCoord;
		uint32 Object = 0;
		uint32 Corner = 0;
	};
	static_assert(sizeof(FFieldSceneCorner) == 32, "the field-scene shader reads 32-byte corners");

	/** A polygon's drawing state as the field-scene shader reads it; the layout matches FFieldPolygon in FieldSceneTypes.ush. */
	struct FFieldScenePolygonState
	{
		/** Its texture page and CLUT as PackTextureView packs them, or NoTextureView. */
		uint32 Texture = 0;
		uint32 Flags = 0;
		uint32 TexelMin = 0;
		uint32 TexelMax = 0;
	};
	static_assert(sizeof(FFieldScenePolygonState) == 16, "the field-scene shader reads 16-byte polygons");

	/**
	 * A map's scenery as the GPU draws it, made once per map: every polygon's corners in its model's space
	 * with their texture coordinates (a quad as the triangles 0-1-2 and 1-3-2), and each polygon's
	 * texture and flags; after them the gears' models loaded when it was made (each floor shadow and
	 * each bone's part, as the core lays them out), remade whenever those change. A corner the scene
	 * joins to another model (Field/FieldSceneJoins.h) is that model's point, drawn by its matrix, so the
	 * two models' edges come out of the same numbers and meet to the pixel. A frontend keeps the buffers made from it.
	 */
	class FFieldSceneMesh
	{
	public:
		WELTALLCORE_API explicit FFieldSceneMesh(const FFieldScene& Scene);
		/** The scenery and the gears laid out as Gears, whose models' revision is GearLayout; the map's sprites drawn from SpriteSheets. */
		WELTALLCORE_API FFieldSceneMesh(const FFieldScene& Scene, std::span<const FFieldGearLayoutItem> Gears, uint32 GearLayout,
			std::span<const FTextureRegion> SpriteSheets = {});

		/** Draws the scenery's polygons that have one from a texture pack's picture of their whole surface. Before the mesh is first drawn. */
		WELTALLCORE_API void DrawSurfaces(const FFieldScene& Scene, const FFieldSurfaces& Surfaces);
		/** Those pictures. */
		std::span<const FDrawnPicture> Pictures() const { return SurfacePictures; }

		/** The gears' polygons follow the scenery's: the frame's gear polygon Index is mesh polygon FirstGearPolygon() + Index. */
		uint32 FirstGearPolygon() const { return SceneryPolygons; }
		uint32 GearPolygons() const { return Polygons() - SceneryPolygons; }
		/** The revision of the gears' models the mesh holds. */
		uint32 GearLayout() const { return GearRevision; }
		/** The first object row the gears' objects are drawn by: after the scenery's models and the identity. */
		uint32 FirstGearObject() const { return GearObjectRow; }
		uint32 ViewSpaceObject() const { return GearObjectRow - 1; }
		/** How a gear polygon blends: bit 0 semi-transparent, bit 1 textured, bits 2-3 its page's blend mode. */
		uint8 GearBlend(uint32 Index) const { return GearBlends[Index]; }

		/**
		 * The pictures its polygons read, the scenery's as FieldSceneryTextureRegions finds them, the map's sprite
		 * sheets, then the gears', merged as the scenery's are.
		 */
		std::span<const FTextureRegion> TextureRegions() const { return Regions; }

		/** The scenery's polygons with a joined corner, in rising order: drawn from corners of their own while a join of theirs does not hold. */
		std::span<const uint32> JoinedPolygons() const { return JoinedPolygonList; }

		/** The polygon's corners in the mesh, three per triangle it is drawn as. */
		uint32 FirstCorner(uint32 Polygon) const { return PolygonCorners[Polygon]; }
		uint32 CornerCount(uint32 Polygon) const { return PolygonCorners[Polygon + 1] - PolygonCorners[Polygon]; }
		uint32 Corners() const { return static_cast<uint32>(CornerData.size()); }
		std::span<const FFieldSceneCorner> CornerList() const { return CornerData; }
		/** The polygon a corner of the mesh belongs to. */
		uint32 CornerPolygon(uint32 Corner) const { return CornerData[Corner].Polygon; }
		FFloat2 CornerTexel(uint32 Corner) const { return CornerData[Corner].TexCoord; }
		uint32 Polygons() const { return static_cast<uint32>(PolygonData.size()); }
		std::span<const FFieldScenePolygonState> States() const { return PolygonData; }

	private:
		void AddScenery(const FFieldScene& Scene);
		void AddGears(std::span<const FFieldGearLayoutItem> Gears);

		std::vector<FFieldSceneCorner> CornerData;
		std::vector<FFieldScenePolygonState> PolygonData;
		std::vector<uint32> PolygonCorners;
		std::vector<uint32> JoinedPolygonList;
		uint32 SceneryPolygons = 0;
		uint32 GearRevision = 0;
		uint32 GearObjectRow = 0;
		std::vector<uint8> GearBlends;
		std::vector<FDrawnPicture> SurfacePictures;
		std::vector<FTextureRegion> Regions;
	};

	/** How a stretch of the drawing meets the depth buffer and the pixels the characters' sprites and the 3D models mark in it. */
	enum class EFieldRunDepth : uint8
	{
		/** As the painter's order draws it: no depth. */
		None,
		/** The sprites' and the models' opaque texels: their depth less the margin, marking their pixels, no colour. */
		Mask,
		/** As Mask, beside the models' marks alone, once they are made: the scenery drawn over the models (OverModels) where none stands. */
		MaskBesideModels,
		/** As MaskBesideModels, beside the sprites' marks too: the ground drawn over the models (GroundOverModels). */
		MaskBesideMarks,
		/**
		 * As the painter's order draws it outside the marked pixels, its depth kept there; against the depth inside them
		 * (the scenery sorted by depth: against the depth everywhere).
		 */
		Masked,
		/**
		 * As Masked, but over the models' marks as the painter's order draws it, keeping no depth there: what the models stand
		 * in or show through (the battle's stage, its effects). The sprites' rule: in the order outside the sprites' marks,
		 * against the depth inside them. The scenery's: against the depth beside the models' marks.
		 */
		OverModels,
		/** As OverModels, but never over the sprites' marks: the ground the sprites stand on (FScenePolygonItem::bGround). */
		GroundOverModels,
		/** A sprite's or a model's own texels: inside the marked pixels, against the depth less the margin, noting where it drew. */
		InsideMask,
		/**
		 * A sprite's or a model's depth again where it just drew, as far behind it as the margin: what is drawn after it
		 * covers it unless clearly behind it. No colour.
		 */
		PushedBack,
		/**
		 * A shadow on its floor: never over a sprite's marked pixels, elsewhere as the painter's order draws it; where the
		 * drawing knows the floor's up (FFieldSceneDraw::FloorUp), not where what was drawn there before it stands well above
		 * its floor (a ledge or a wall in front of it), and over a model's pixels only where it stands close to the floor
		 * (a gear's soles).
		 */
		OutsideMask,
	};

	/** Whose depth a run's polygons stand at against the depth buffer, and the margins they keep there. */
	enum class EFieldDepthRule : uint8
	{
		/** Sprites and particles: their ordering-table entries' far edges (the sprites' margin), the rest at their own depth. */
		Entry,
		/**
		 * Polygons of 3D models (the gears', the children's) at their own depth, marking their pixels with a bit of their
		 * own: within the models' margin of the nearest the order decides, beyond it the depth.
		 */
		Model,
		/**
		 * The scenery sorted by depth (EFieldSorting::DepthBufferWithScenery): within the decals' margin of the nearest
		 * surface, measured across the polygon's plane, the order decides; beyond it the depth.
		 */
		Scenery,
	};

	/** A stretch of the drawing done with one state. */
	struct FFieldDrawRun
	{
		uint32 FirstVertex = 0;
		uint32 VertexCount = 0;
		/** Which texels the shader keeps (EFieldPass). */
		uint8 Pass = 0;
		EBlendMode Blend = EBlendMode::Average;
		EFieldRunDepth Depth = EFieldRunDepth::None;
		/** Where it is tested against the depth, it also writes its own. */
		bool bDepthWrite = false;
		EFieldDepthRule Rule = EFieldDepthRule::Entry;
		/** A prepass of polygons without a hole: their depth is written without reading a texel. */
		bool bWhole = false;
	};

	/** A corner of the screen wave's grid: where it is drawn, and the place of the scene drawn so far it shows, both on the 320 x 224 screen. */
	struct FFieldWaveCorner
	{
		FFloat2 Position;
		FFloat2 Source;
	};

	/**
	 * A scene staged before a painted picture (FFieldSceneObject::bPicture), as a view wider than the original's screen
	 * draws it: the picture stretched across about the screen's middle, as far as 21:9, and everything else moved sideways
	 * with it by where it stands, keeping its shape. Made with the frame's drawing; the view's width applies it as the
	 * frame is drawn (StretchFieldPictureScene).
	 */
	struct FFieldPictureStretch
	{
		/** Whether the frame has a picture: when not, the rest is empty. */
		bool bStaged = false;
		/** The objects (by their rows' number, rows / 3) of the pictures. */
		std::vector<int32> Pictures;
		/** Per object, the object whose place in view space moves it, or NoAnchor: a picture, the identity, the cloths' view. */
		std::vector<int32> ObjectAnchors;
		/**
		 * Per dynamic corner, the point (in its object's space) whose place in view space moves it: a character's origin,
		 * a particle's middle, a child's model's origin, a cloth's gear's place; where CornerMoves is 0 the corner moves
		 * with its object instead.
		 */
		std::vector<FFloat3> CornerAnchors;
		std::vector<uint8> CornerMoves;

		static constexpr int32 NoAnchor = -1;
	};

	/**
	 * One frame of the field as the GPU draws it, made on the game thread from the core's frame: the
	 * scenery's mesh drawn by its models' matrices, the characters' and the particles' quads, already
	 * in view space, and the models whose vertices or texels changed, each tick, as their own corners.
	 */
	struct FFieldSceneDraw
	{
		/** Three rows per object, from local to view space. */
		std::vector<FFloat4> Objects;
		/** From this row on, camera movement transforms only the sprite's origin. */
		int32 FirstSpriteRow = std::numeric_limits<int32>::max();
		/** Per polygon, its corners' colors this frame (the first's top byte FieldColorFlags): the scenery's, the gears', then the dynamic polygons'. */
		std::vector<FSceneColors> Colors;
		/**
		 * The dynamic corners and states, after the mesh's: the characters' quads, the particles' from
		 * ParticleCorners, the children's models' polygons, the polygons of models whose vertices or texels
		 * changed, the panorama's BackdropCornerCount from BackdropCorners, then the gears' cloths' triangles.
		 */
		std::vector<FFieldSceneCorner> DynamicCorners;
		std::vector<FFieldScenePolygonState> DynamicPolygons;
		/** The whole cells the characters' quads show, of which a quad clipped at a waterline shows some rows. */
		std::vector<FTextureRegion> SpriteCells;
		/** The pictures of a texture pack's its polygons draw through views of their own. */
		std::vector<FDrawnPicture> Pictures;
		uint32 ParticleCorners = 0;
		/** Per polygon of the children's models, the dynamic corner it starts at, or NoRedirect for one not drawn. */
		std::vector<uint32> SpriteModelCorners;
		uint32 BackdropCorners = 0;
		uint32 BackdropCornerCount = 0;
		/** The panorama's packets across the widest view drawn. */
		std::vector<FFieldBackdropQuad> BackdropQuads;
		/** The pictures its strip is drawn from (PanoramaTextureRegions). */
		std::vector<FTextureRegion> BackdropRegions;
		/** Per polygon of the mesh, the dynamic corner its changed copy starts at, or NoRedirect to draw the mesh's. */
		std::vector<uint32> Redirects;
		/** The first corner (in the whole numbering) of the gears' cloth triangles, three each. */
		uint32 FirstClothCorner = 0;
		/** Whether the gears' part of the frame fits the mesh: when not, nothing of the gears is drawn. */
		bool bGearsDrawn = false;
		/** The corners in drawing order, numbered the mesh's first and then the dynamic ones; with SolidCorner, a solid polygon's. */
		std::vector<uint32> Order;
		std::vector<FFieldDrawRun> Runs;
		/**
		 * The screen wave: the runs before WaveRuns are drawn, then drawn again through the grid's
		 * triangles (the whole target first, as it is, beside the wave), and the rest of the runs over it.
		 */
		bool bWave = false;
		int32 WaveRuns = 0;
		std::vector<FFieldWaveCorner> WaveGrid;
		/** The grid a view wider than the screen is drawn through instead, the wave carried on across it. */
		std::vector<FFieldWaveCorner> WideWaveGrid;
		/** The rectangle of the 320 x 224 screen the scene is drawn in, when the scripts narrow it. */
		bool bClipped = false;
		FScreenRect Clip;
		FFloat3 Background;
		float ProjectionDistance = 0.0f;
		EFieldTextureFilter Filter = EFieldTextureFilter::Nearest;
		EFieldTextureFilter SpriteFilter = EFieldTextureFilter::Nearest;
		EFieldAntiAliasing AntiAliasing = EFieldAntiAliasing::None;
		bool bDepthBuffer = false;
		/** The world's up in view space, which the shadows' floors face; zero where the shadows are drawn as the painter's order alone. */
		FFloat3 FloorUp;
		/**
		 * What gives a point of the view drawn (its x, y, z and 1) the depth it had in the tick's own, which the sprites'
		 * ordering-table entries count in: its z, until the view moves on from the tick's.
		 */
		FFloat4 TickDepth = FFloat4(0.0f, 0.0f, 1.0f, 0.0f);
		FFieldPictureStretch PictureStretch;

		static constexpr uint32 NoRedirect = 0xFFFFFFFF;
		/**
		 * On a corner in Order: every texel its polygon draws from is drawn by the pass that draws it, so that no pixel of it has
		 * a hole; the value matches FieldSceneTypes.ush.
		 */
		static constexpr uint32 SolidCorner = 0x80000000;
	};

	/** Makes a frame's drawing of the scenery alone from the core's evaluation of it (under the options' culling), reusing Draw's memory. */
	WELTALLCORE_API void BuildFieldSceneDraw(const FFieldScene& Scene, const FFieldSceneFrame& Frame, const FFieldView& View,
		const FFieldSceneMesh& Mesh, const FFieldRenderOptions& Options, FFieldSceneDraw& Draw);

	/**
	 * Makes a displayed frame's drawing of the field from its latest tick's frame: what moves between
	 * ticks (the models, the characters, the projection) drawn Alpha of the way from the tick before's
	 * Previous, unless the view cut or the thing jumped; cels and colours the latest tick's. Reuses Draw's memory.
	 * TexelKinds, following what the frame is drawn from exactly as the GPU will have it, tells the polygons without a hole and
	 * lets a semi-transparent polygon's pass with no texels to draw be left out. With Packs, those of the characters, drawn from
	 * SpriteVram, that one has whole pictures of are drawn from them. Returns whether it drew between the two (no cut).
	 */
	WELTALLCORE_API bool BuildFieldFrameDraw(const FFieldScene& Scene, const FFieldFrame& Latest, const FFieldFrame* Previous, float Alpha,
		const FFieldSceneMesh& Mesh, const FFieldRenderOptions& Options, FFieldSceneDraw& Draw, FTexelKindCache* TexelKinds = nullptr,
		IScenePictures* Packs = nullptr, const FVram* SpriteVram = nullptr);

	/**
	 * Moves a frame's drawing from the view it was made under (From, world to view) to another (To): every object's
	 * rows, so the scene and what is placed in view space with it are shown as To sees them. The player's moves of the
	 * view between two frames, shown at once.
	 */
	WELTALLCORE_API void MoveFieldSceneView(FFieldSceneDraw& Draw, const FAffine& From, const FAffine& To);

	/**
	 * Moves a field scene drawn under Latest's view, Alpha of the way from Previous's where it blended, to the same views
	 * without the whole steps the game's look-at takes, where the frames know them: the rounding shakes a moving camera by
	 * a fraction of the original's pixel from tick to tick, which a display many times its size shows.
	 */
	WELTALLCORE_API void UnroundFieldSceneView(FFieldSceneDraw& Draw, const FFieldFrame& Latest, const FFieldFrame* Previous, float Alpha);

	/**
	 * How far a scene staged before a picture stretches across a target of this size: its width over the original screen's (the
	 * 320 x 224 screen, which fills the target's height), as far as 21:9; 1 for a target no wider than the screen.
	 */
	WELTALLCORE_API float FieldPictureStretchFactor(int32 Width, int32 Height);

	/** The part of a target of this size a scene staged before a picture is drawn in: the whole target, or 21:9 of it about its middle. */
	WELTALLCORE_API FDisplayRect FieldPictureArea(int32 Width, int32 Height);

	/**
	 * A frame's object rows and dynamic corners as a scene staged before a picture is drawn Factor times as wide
	 * (FFieldPictureStretch): each picture's rows scaled across, every other object moved by its anchor's place, each
	 * dynamic corner that has an anchor moved by it. Returns false, leaving both untouched, when there is nothing to stretch.
	 */
	WELTALLCORE_API bool StretchFieldPictureScene(const FFieldSceneDraw& Draw, float Factor, std::vector<FFloat4>& Objects, std::vector<FFieldSceneCorner>& Corners);
}
