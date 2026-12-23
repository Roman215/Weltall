#pragma once

#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "Field/FieldRenderOptions.h"
#include "Graphics/TexelKinds.h"
#include "Scene/WorldMapFrameDraw.h"
#include "WorldMap/WorldMapFrame.h"
#include "WorldMap/WorldMapFrameBlend.h"

#include <initializer_list>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace Weltall
{
	class FWorldMapGroundPictures;
	class FWorldMapProgram;
	class IDisplayDevice;
	struct FWorldMapScene;

	/** The world map's screen, laid out in the picture's middle as the field's is; the scene and the fade take its rows across the picture. */
	inline constexpr FScreenSize WorldMapScreenSize{320, 216};

	/** How the game shows the world map (and the arena, drawn the same way) under the player's options for the field. */
	WELTALLCORE_API FWorldMapRenderOptions WorldMapOptionsOf(const FFieldRenderOptions& Field);

	/**
	 * The world map program shown at the display's rate: its latest frame's scene and its 2D layer (the minimap, the windows,
	 * the fade), textured from VRAM as the frame left it, drawn in between the tick before and the latest; nothing before its
	 * first frame.
	 */
	class FWorldMapDisplay
	{
	public:
		WELTALLCORE_API explicit FWorldMapDisplay(IDisplayDevice& InDevice);
		WELTALLCORE_API ~FWorldMapDisplay();

		/**
		 * After each of the program's frames: VRAM as the frame left it. bNewProgram: another run of the world map, whose
		 * frames start afresh, after Shown, the last frame the display showed before it.
		 */
		WELTALLCORE_API void Follow(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options, bool bNewProgram, const FDisplayFrame& Shown);

		/**
		 * Adds to Frame what the display shows Alpha of the way from the program's frame before to its latest, or in one of its
		 * own fades makes it the picture it darkens (Shown, the frame the display shows now, where the fade has drawn nothing
		 * yet); false, nothing added, before its first.
		 */
		WELTALLCORE_API bool Capture(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options, float Alpha, const FDisplayFrame& Shown, FDisplayFrame& Frame);

		/** Adds the map's latest picture standing still, as it was before the fade its menu opens with: what the menu is drawn over. */
		bool CaptureStill(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options, FDisplayFrame& Frame) { return CaptureMap(Program, Options, 1.0f, Frame); }

	private:
		/** Lists of the program's latest frame, one over the next, paired with those of the frame before. */
		struct FLayer
		{
			FDrawList Latest;
			FDrawList Previous;
			std::vector<int32> Matches;
			bool bPrevious = false;
		};

		void Gather(const FWorldMapFrame& Latest, const FWorldMapFrame* Previous, std::initializer_list<FDrawList FWorldMapFrame::*> From, FLayer& Layer);
		bool CaptureMap(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options, float Alpha, FDisplayFrame& Frame);
		void AddLayer(const FLayer& Layer, EDisplayPlace Place, float Alpha, FDisplayFrame& Frame);
		void BuildDraw(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options, FTexelKindCache* Kinds);
		/** Finds the pictures a texture pack has of the scene's ground, where the scene or the packs are others than when last asked. */
		void FollowGround(const FWorldMapProgram& Program);

		IDisplayDevice& Device;
		std::shared_ptr<IDisplayVram> Vram;
		/** The screen before the world map started, which its entry fades. */
		FDisplayFrame ScreenBefore;
		/** The minimap and the windows, and the fade, as Follow found them; the anchors' pairs. */
		FLayer Overlays;
		FLayer Fade;
		std::vector<int32> AnchorMatches;
		std::vector<std::pair<uint32, int32>> MatchScratch;
		bool bPreviousFollows = false;
		FWorldMapFrameBlend Blend;
		/** The latest frame's drawing, built once a tick and moved to each display frame's blend, its options, and where its horizon lies. */
		FFieldSceneDraw BuiltDraw;
		FWorldMapDrawLayout BuiltLayout;
		std::optional<FWorldMapRenderOptions> BuiltOptions;
		/** The pictures of the scene's ground, if any, and the scene and the packs they were found for. */
		const FWorldMapGroundPictures* Ground = nullptr;
		const FWorldMapScene* GroundScene = nullptr;
		int32 GroundSceneNumber = 0;
		uint64 GroundGeneration = 0;
		/** What the drawing knows of the texels VRAM holds. */
		FTexelKindCache TexelKinds;
		/** The field scene's passes draw a scene's mesh and the frame's own polygons; the world map's are all its own. */
		std::shared_ptr<const IDisplaySceneMesh> NoMesh;
		TDisplayPool<FFieldSceneDraw> Draws;
		TDisplayPool<FDisplayList> Lists;
	};
}
