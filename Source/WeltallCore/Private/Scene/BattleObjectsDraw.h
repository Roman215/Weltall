#pragma once

#include "Scene/FieldSceneDraw.h"
#include "Scene/ScenePolygonOrder.h"
#include "Scene/SurfaceDrawing.h"

#include <optional>
#include <vector>

namespace Weltall
{
	struct FBattleDrawnPolygon;
	struct FBattleFrameBlend;
	struct FBattleObjectLink;
	struct FBattleObjectsFrame;
	struct FBattleShowFrame;

	/** The pictures texture packs hold of the stage's and the 3D objects' whole surfaces, as one frame's drawing asks for them. */
	class FBattleSurfaces
	{
	public:
		/** InVram: what the frame's textures are read from. Null either way for none of them. */
		FBattleSurfaces(IScenePictures* InPacks, const FVram* InVram);

		/**
		 * Draws the part's polygon just added to Draw, whose texels are opaque, from the picture of its surface where a pack has
		 * one and it has been read.
		 */
		void Draw(const FBattleObjectsFrame& Objects, const FBattleDrawnPolygon& Polygon, FFieldSceneDraw& Into);

	private:
		/** Null where there is nothing to draw. */
		IScenePictures* Packs = nullptr;
		const FVram* Vram = nullptr;
		/** What packs have of each of the frame's parts, once asked. */
		std::vector<std::optional<const FSurfacePictures::FPart*>> Parts;
		FDrawnSurfaces Drawn;
	};

	/**
	 * What a link of the stage's and the 3D objects' drawing draws, as the field scene's passes take it: a part's polygon,
	 * an object's floor shadow, a cloth's triangle or a trail's quad, its corners in view space as the GTE drew them (a
	 * trail's on the screen at the projection's distance) and moved as Blend draws them between frames (none: as they are),
	 * textured from VRAM as its packet is, into Draw's dynamic polygons and Items. Under a depth sorting the 3D objects are
	 * sorted as models and the stage is drawn over them in the order, sorted by depth beside them with bSceneryByDepth. A
	 * part's polygon is drawn from Surfaces where they have it.
	 */
	void AddBattleObjectLink(const FBattleShowFrame& Frame, const FBattleFrameBlend* Blend, const FBattleObjectLink& Link, bool bSceneryByDepth,
		FBattleSurfaces& Surfaces, FFieldSceneDraw& Draw, std::vector<FScenePolygonItem>& Items);
}
