#pragma once

#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "Display/MovieDisplay.h"
#include "Field/FieldGearDrawing.h"
#include "Field/FieldRenderOptions.h"
#include "Field/FieldScreenInVram.h"
#include "Graphics/TexelKinds.h"
#include "Menu/MenuButtonIcons.h"
#include "Scene/FieldSceneDraw.h"
#include "Scene/FieldSurfaces.h"

#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace Weltall
{
	class FFieldProgram;
	class IButtonGlyphs;
	class IDisplayDevice;
	struct FFieldFrame;
	struct FFieldScene;

	/**
	 * The Field program shown at the display's rate: its scenery, characters and 2D layer drawn between its latest two frames,
	 * or the movie it plays full screen (over the field, with the message windows over the picture; in the scene, through VRAM,
	 * where the map's models show it); and the picture of the screen the field takes, drawn over it as the frames say.
	 */
	class FFieldDisplay
	{
	public:
		WELTALLCORE_API explicit FFieldDisplay(IDisplayDevice& InDevice);
		WELTALLCORE_API ~FFieldDisplay();

		/**
		 * After each of the program's frames: VRAM as the frame left it, a new map's scenery, the 2D layer's pairing with the
		 * frame before, the movie's picture. bNewProgram: the program is another run of the field, whose maps and frames start
		 * afresh, after Shown, the last frame the display showed before it: what the screen still holds when its first frame
		 * takes a picture. The text's buttons are as Glyphs shows them (none: the font's own).
		 */
		WELTALLCORE_API void Follow(const FFieldProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, bool bNewProgram,
			const FDisplayFrame& Shown);

		/**
		 * Adds to Frame what the display shows Alpha of the way from the program's frame before its latest to the latest, the
		 * text's buttons as Glyphs shows them (none: the font's own); false, nothing added, before its first.
		 */
		WELTALLCORE_API bool Capture(const FFieldProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha, FDisplayFrame& Frame);

		/** Adds the field's latest picture standing still, without the menu's shading: what a menu is drawn over. False before its first. */
		WELTALLCORE_API bool CaptureStill(const FFieldProgram& Program, const FFieldRenderOptions& Options, FDisplayFrame& Frame);

	private:
		/** What the display showed of a frame: the movie's picture over or instead of the field, if one was shown. */
		struct FShownMovie
		{
			std::shared_ptr<const FDisplayMovie> Layer;
			bool bOverField = false;
		};

		/** The frames a displayed frame is drawn between, and the VRAMs it is drawn from, on the GPU and the core's. */
		struct FSource
		{
			const FFieldScene& Scene;
			const FVram& SceneVram;
			const std::shared_ptr<IDisplayVram>& Vram;
			const FFieldFrame& Now;
			/** None: Now as it is. */
			const FFieldFrame* Before = nullptr;
			float Alpha = 1.0f;
		};

		/** A captured frame's parts, still being made. */
		struct FMade
		{
			std::shared_ptr<FFieldSceneDraw> Draw;
			std::shared_ptr<FDisplayList> List;
			/** The scene was drawn between the two frames. */
			bool bBlended = false;
		};

		/** The picture of the screen a tick took: the frame shown before it, as the display showed it, with VRAM and the scenery as they were. */
		void TakePicture(const FFieldProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs);
		/** Makes a displayed frame of Source, texture packs' pictures bound, and adds its layers to Frame, their contents left for the caller to finish. */
		FMade Add(const FSource& Source, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, const FShownMovie& Movie, FDisplayFrame& Frame);
		/** The layers of a scene, its 2D layer and the picture of the screen among it. */
		void AddLayers(const std::shared_ptr<IDisplayVram>& Vram, const FFieldFrame& Now, uint32 LayerIndex, const FMade& Made, FDisplayFrame& Frame);
		/** A list to fill, drawn from Vram, the compass as Options has it. */
		std::shared_ptr<FDisplayList> TakeList(const std::shared_ptr<IDisplayVram>& Vram, const FFieldRenderOptions& Options);
		/**
		 * Builds Source's scene for the mesh, binds the texture packs' pictures of what it and List draw, and builds it again where
		 * they are other than it was built for. Whether it was drawn between the two frames.
		 */
		bool BuildScene(const FSource& Source, const FFieldRenderOptions& Options, const FDrawList& List, FFieldSceneDraw& Draw);
		/** The player's buttons in place of the text's button glyphs, LayerIndex kept in step. */
		void ShowTextButtons(const FFieldFrame& Now, const IButtonGlyphs* Glyphs, FDisplayList& List, uint32& LayerIndex);
		void WriteScreen(IDisplayVram& Into, const std::vector<FFieldScreenInVram>& Written);

		IDisplayDevice& Device;
		std::shared_ptr<IDisplayVram> Vram;
		std::shared_ptr<IDisplayVram> IconVram;
		FMenuButtonIcons Icons;
		std::shared_ptr<const IDisplaySceneMesh> Mesh;
		/** The field's count of map loads and the gears' layout the mesh was built for. */
		int32 MeshMapLoads = 0;
		uint32 MeshGears = 0;
		std::vector<FFieldGearLayoutItem> GearLayout;
		/** The pictures of whole surfaces the scenery is drawn from. */
		FFieldSurfaces Surfaces;
		/** The 2D layer's primitives paired between the two frames. */
		std::vector<int32> Matches;
		std::vector<std::pair<uint32, int32>> MatchScratch;
		FMovieDisplay Movie;
		/** The movie the display shows of the latest frame. */
		FShownMovie ShownMovie;
		/** The picture of the screen the frames draw while the field shows it, and the count of pictures taken it is. */
		std::shared_ptr<IDisplayPicture> Picture;
		int32 PicturesTaken = 0;
		/** What the display showed before the program's first frame, kept until it has shown one of its own. */
		FDisplayFrame ScreenBefore;
		/** The pictures by their count, while VRAM holds pixels of them (the latest's too), and where VRAM was last given them. */
		std::map<int32, std::shared_ptr<IDisplayPicture>> Pictures;
		std::vector<FFieldScreenInVram> ScreenWritten;
		TDisplayPool<FFieldSceneDraw> Draws;
		TDisplayPool<FDisplayList> Lists;
		/** The latest picture standing still, and what it shows: the map's load, its tick, the options and the mesh it was drawn with. */
		std::shared_ptr<IDisplayPicture> Still;
		int32 StillMapLoads = 0;
		uint32 StillTick = 0;
		FFieldRenderOptions StillOptions;
		std::shared_ptr<const IDisplaySceneMesh> StillMesh;
		FTexelKindCache TexelKinds;
	};
}
