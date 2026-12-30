#pragma once

#include "Battle/Show/BattleFrameBlend.h"
#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "Field/FieldRenderOptions.h"
#include "Graphics/TexelKinds.h"
#include "Menu/MenuButtonIcons.h"
#include "Menu/MenuDrawing.h"
#include "Menu/MenuPrimitive.h"
#include "Scene/BattleFrameDraw.h"
#include "Scene/BattleTransitionDraw.h"

#include <memory>

namespace Weltall
{
	class FBattleGameProgram;
	class FDeathblowListScreen;
	class IButtonGlyphs;
	class IDisplayDevice;

	/**
	 * Adds a battle frame's layers in their turn: the scene, the fade over its rows, what is drawn over the fade, the HUD on
	 * the screen in the picture's middle, what is drawn over the HUD. The lists that hold something are taken out of Draw.
	 */
	WELTALLCORE_API void AddBattleLayers(const std::shared_ptr<FBattleFrameDraw>& Draw, const std::shared_ptr<const IDisplaySceneMesh>& Mesh,
		const std::shared_ptr<IDisplayVram>& Vram, const std::shared_ptr<IDisplayVram>& IconVram, TDisplayPool<FDisplayList>& Lists, FDisplayFrame& Frame);

	/**
	 * The Battle program shown at the display's rate, from its show's latest frame: the stage's model, the 3D objects (their
	 * parts, shadows, cloths and trails), the combatants' sprites, their shadows and the target markers over the frame's clear
	 * colour, then the fade, the HUD and the numbers, textured from the show's VRAM; black until the show has begun. The HUD's
	 * button pictures show the player's own buttons (FMenuButtonIcons). A battle first shows its transition: the picture of the
	 * screen before it broken into shards, or drawn as the mesh its kind asks for. Between two of the show's frames the scene is
	 * drawn blended from the one before to the latest (BlendBattleFrames), and the HUD's moving parts likewise from their places
	 * in both (BattleHudBlendKeys). While a screen wave holds the battle, the display shows the picture of the screen before it
	 * in the wave's mesh.
	 */
	class FBattleDisplay
	{
	public:
		WELTALLCORE_API explicit FBattleDisplay(IDisplayDevice& InDevice);
		WELTALLCORE_API ~FBattleDisplay();

		/** Whether the game has the Japanese commands (FKernelPad::HasJapaneseCommands): its roles' buttons and its sheet's pictures. */
		void SetJapaneseCommands(bool bInJapaneseCommands)
		{
			bJapaneseCommands = bInJapaneseCommands;
			Icons.SetJapaneseCommands(bInJapaneseCommands);
		}

		/**
		 * After each of the program's frames: VRAM as the show's frame left it. bNewProgram: another battle, whose frames start
		 * afresh. Shown: the last frame the display showed before this one.
		 */
		WELTALLCORE_API void Follow(const FBattleGameProgram& Program, const FFieldRenderOptions& Options, bool bNewProgram, const FDisplayFrame& Shown);

		/**
		 * Adds to Frame the transition Alpha of the way from its frame before to its latest, then the show's latest frame Alpha
		 * of the way from the one before it, when that one was displayed in the program's frame before, the player's buttons as
		 * Glyphs shows them (none: the game's pictures); false, nothing added, before either.
		 */
		WELTALLCORE_API bool Capture(const FBattleGameProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha,
			FDisplayFrame& Frame);

		/** Adds the Deathblow list open over the battle to Frame, the buttons as Glyphs shows them (none: the game's pictures). */
		WELTALLCORE_API void AddDeathblowList(const FDeathblowListScreen& List, const FBattleGameProgram& Program, const IButtonGlyphs* Glyphs, FDisplayFrame& Frame);

	private:
		/** The show's frame. */
		void CaptureShow(const FBattleGameProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha, FDisplayFrame& Frame);

		IDisplayDevice& Device;
		std::shared_ptr<IDisplayVram> Vram;
		/** What the blend needs of the show's latest frame and of the one before it, and whether that one came a program's frame before. */
		FBattleFrameKeep LatestKept;
		FBattleFrameKeep PreviousKept;
		bool bKept = false;
		bool bPreviousFollows = false;
		FBattleFrameBlend Blend;
		FBattleFrameBlendScratch BlendScratch;
		/** The field scene's passes draw a scene's mesh and the frame's own polygons; the battle's are all its own. */
		std::shared_ptr<const IDisplaySceneMesh> NoMesh;
		/** The HUD's primitives as the menus' builder takes them, and the builder. */
		FMenuFrame HudFrame;
		FMenuDrawBuilder HudBuilder;
		bool bJapaneseCommands = false;
		FMenuButtonIcons Icons;
		std::shared_ptr<IDisplayVram> IconVram;
		/** The Deathblow list's text, and the buttons it shows as the menus' builder takes them. */
		std::shared_ptr<IDisplayVram> ListVram;
		std::vector<FTextButtonCell> ListCells;
		FMenuFrame ListButtons;
		FMenuDrawBuilder ListBuilder;
		/** What the frames' drawing knows of the texels VRAM holds. */
		FTexelKindCache TexelKinds;
		/** The picture of the screen before the battle, kept while its transition runs, and the transition's drawing. */
		std::shared_ptr<IDisplayPicture> ScreenBefore;
		FBattleTransitionDrawBuilder Transition;
		/** The picture of the screen before a screen wave and the wave's draw buffers, kept while it runs. */
		std::shared_ptr<IDisplayPicture> ScreenWave;
		std::shared_ptr<IDisplayBuffers> WaveBuffers;
		TDisplayPool<FBattleFrameDraw> Draws;
		TDisplayPool<FBattleTransitionDraw> TransitionDraws;
		TDisplayPool<FDisplayList> Lists;
	};
}
