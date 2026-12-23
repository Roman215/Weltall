#pragma once

#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "Menu/MenuButtonIcons.h"
#include "Menu/MenuDrawing.h"
#include "Menu/MenuPrimitive.h"
#include "Scene/WorldMapFrameDraw.h"
#include "WorldMap/WorldMapFrameBlend.h"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace Weltall
{
	class FBattlingGameProgram;
	class IButtonGlyphs;
	class IDisplayDevice;
	struct FBattlingFrame;

	/**
	 * The Battling program shown at the display's rate: its latest frame's scene (the sky, the arena's ground and wall, the
	 * gears and their shadows) over the frame's clear colour and its labels and HUD over the scene, textured from the program's
	 * VRAM, drawn in between the pass before and the latest; a paused frame's layer over the picture the pause captured,
	 * blurred; the menus' demonstration's gears over its frames before, dimmed; black before its first frame. The buttons its
	 * text shows or names (the tutorial's messages, the menus' help lines) are the player's own.
	 */
	class FBattlingDisplay
	{
	public:
		WELTALLCORE_API explicit FBattlingDisplay(IDisplayDevice& InDevice);
		WELTALLCORE_API ~FBattlingDisplay();

		/** After each of the program's frames: VRAM as it stands, and the two frames' anchors paired. bNewProgram: another run, whose frames start afresh. */
		WELTALLCORE_API void Follow(const FBattlingGameProgram& Program, const FWorldMapRenderOptions& Options, bool bNewProgram);

		/**
		 * Adds to Frame what the display shows Alpha of the way from the program's frame before to its latest, the player's
		 * buttons as Glyphs shows them (none: the game's own text); false, nothing added, before its first.
		 */
		WELTALLCORE_API bool Capture(const FBattlingGameProgram& Program, const FWorldMapRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha,
			FDisplayFrame& Frame);

	private:
		/** A frame's scene, Drawn the blend with the one before (none: as it is). */
		std::shared_ptr<FFieldSceneDraw> MakeScene(const FBattlingFrame& Shown, const FWorldMapFrameBlend* Drawn, const FWorldMapRenderOptions& Options);
		/** A frame's 2D layer Alpha of the way from Previous's (none: as it is): the winner screen's 640 columns span the place of the bout's 320. */
		std::shared_ptr<FDisplayList> MakeList(const FBattlingFrame& Shown, const FBattlingFrame* Previous, float Alpha, const IButtonGlyphs* Glyphs);
		/** The picture a pause captured, made once. */
		void FollowPaused(const FBattlingFrame& Picture, const FWorldMapRenderOptions& Options, const IButtonGlyphs* Glyphs);

		IDisplayDevice& Device;
		std::shared_ptr<IDisplayVram> Vram;
		std::vector<int32> AnchorMatches;
		std::vector<std::pair<uint32, int32>> MatchScratch;
		bool bPreviousFollows = false;
		FWorldMapFrameBlend Blend;
		/** The frames' 2D layers as the menus' builder takes them, and the builder, which draws the gauges between the two. */
		FMenuFrame ScreenLatest;
		FMenuFrame ScreenPrevious;
		FMenuDrawBuilder ScreenBuilder;
		FMenuButtonIcons Icons;
		std::shared_ptr<IDisplayVram> IconVram;
		/** The field scene's passes draw a scene's mesh and the frame's own polygons; the arena's are all its own. */
		std::shared_ptr<const IDisplaySceneMesh> NoMesh;
		/** The picture the pause running captured, what it is drawn from, the pass it shows and the options it was made with. */
		struct FPaused
		{
			std::shared_ptr<IDisplayPicture> Picture;
			std::shared_ptr<FFieldSceneDraw> Draw;
			std::shared_ptr<FDisplayList> List;
			uint32 Pass = 0;
			FWorldMapRenderOptions Options;
		};
		std::optional<FPaused> Paused;
		/** The buffers of the demonstration running. */
		std::shared_ptr<IDisplayBuffers> Trails;
		TDisplayPool<FFieldSceneDraw> Draws;
		TDisplayPool<FDisplayList> Lists;
	};
}
