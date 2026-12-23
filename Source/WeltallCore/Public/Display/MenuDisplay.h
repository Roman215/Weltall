#pragma once

#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "Field/FieldFrame.h"
#include "Field/FieldGearDrawing.h"
#include "Field/FieldRenderOptions.h"
#include "Field/FieldScene.h"
#include "Foundation/Result.h"
#include "Menu/MenuButtonIcons.h"
#include "Menu/MenuDrawing.h"
#include "Menu/MenuPrimitive.h"
#include "Scene/FieldSceneDraw.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace Weltall
{
	class FGearModels;
	class FGearShopModel;
	class FMenuProgram;
	class FMenuSpriteSheet;
	class IButtonGlyphs;
	class IDisplayDevice;

	/**
	 * The Menu program shown at the display's rate: its 2D layer and 3D layer drawn between its latest two frames
	 * (FMenuDrawBuilder: the layer's turn and flight in floating point, what moves by its blend key), over the picture it was
	 * opened over, textured from the menu's own VRAM. The gear shop's screen is black instead, its gear drawn under the menu as
	 * the field draws its gears (under the field's options), between the same two frames. Its button pictures show the player's
	 * own buttons (FMenuButtonIcons).
	 */
	class FMenuDisplay
	{
	public:
		WELTALLCORE_API explicit FMenuDisplay(IDisplayDevice& InDevice);
		WELTALLCORE_API ~FMenuDisplay();

		/**
		 * After each of the menu's frames: its latest frame and VRAM. A menu opened afresh starts a new pair of frames. The
		 * reason where the gear shop's gear cannot be drawn: the frame is without it.
		 */
		WELTALLCORE_API std::optional<FError> Follow(const FMenuProgram& Menu, const FFieldRenderOptions& Options);

		/** No menu runs: the next one starts afresh. */
		WELTALLCORE_API void Reset();

		/** Whether the menus draw past the 320 x 224 screen's edges where the display shows them (FMenuDrawBuilder::bWideDrawingArea). */
		void SetWideDrawingArea(bool bWide) { Builder.bWideDrawingArea = bWide; }

		/** Whether the game has the Japanese commands (FKernelPad::HasJapaneseCommands): its roles' buttons and its sheet's pictures. */
		void SetJapaneseCommands(bool bInJapaneseCommands)
		{
			bJapaneseCommands = bInJapaneseCommands;
			Icons.SetJapaneseCommands(bInJapaneseCommands);
		}

		/** Whether it has a frame to show. */
		bool HasFrame() const { return Latest >= 0; }
		/** Whether it is drawn over the picture it was opened over: the gear shop's screen is all its own. */
		bool IsOverPicture() const { return !bGearScene || !GearMesh; }

		/**
		 * Adds to Frame what the display shows Alpha of the way from the menu's frame before its latest to the latest, the
		 * player's buttons as Glyphs shows them (none: the game's pictures); nothing before its first.
		 */
		WELTALLCORE_API void Capture(const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha, FDisplayFrame& Frame);

	private:
		/** The gear shop's gear in the frame kept at Next: its drawing evaluated, the mesh made again when its models change. */
		std::optional<FError> FollowGear(const FGearShopModel& Model, const FMenuFrame& Snapshot, const FFieldRenderOptions& Options, std::size_t Next);

		IDisplayDevice& Device;
		std::shared_ptr<IDisplayVram> Vram;
		const FVram* SourceVram = nullptr;
		/** The last two frames: the latest, and the one before it the display draws from. */
		std::array<FMenuFrame, 2> Frames;
		int32 Latest = -1;
		bool bPrevious = false;
		FMenuDrawBuilder Builder;
		/** The player's button icons: the menus' sheet they swap the game's own symbols from, the port's pictures and their VRAM on the GPU. */
		bool bJapaneseCommands = false;
		const FMenuSpriteSheet* Sheet = nullptr;
		FMenuButtonIcons Icons;
		std::shared_ptr<IDisplayVram> IconVram;
		/** The gear shop's gear in the same two frames, and the mesh of its models (no scenery), which the display frames share. */
		bool bGearScene = false;
		std::array<FFieldFrame, 2> GearFrames;
		FFieldScene NoScenery;
		std::shared_ptr<const IDisplaySceneMesh> GearMesh;
		const FGearModels* MeshModels = nullptr;
		std::vector<FFieldGearLayoutItem> GearLayout;
		TDisplayPool<FDisplayList> Lists;
		TDisplayPool<FFieldSceneDraw> Draws;
	};
}
