#pragma once

#include "Display/BattleDisplay.h"
#include "Display/BattlingDisplay.h"
#include "Display/DisplayFrame.h"
#include "Display/FieldDisplay.h"
#include "Display/MenuDisplay.h"
#include "Display/MovieDisplay.h"
#include "Display/NoticeDisplay.h"
#include "Display/OverlayDisplay.h"
#include "Display/WorldMapDisplay.h"

#include <string>

namespace Weltall
{
	class FGameRun;
	class IDisplayDevice;

	/**
	 * The game (FGameRun) as a frontend's display shows it: what its programs draw, followed at each of the game's frames, and
	 * the port's own layers over it. A frontend draws the frames captured, whatever its GPU.
	 */
	class FGameDisplay
	{
	public:
		/** InVersion: the port's, as the title names it. The device must outlive the display and its frames. */
		WELTALLCORE_API FGameDisplay(IDisplayDevice& Device, std::string InVersion);

		/** The console started, or started again (IGameRunView::StartConsole). */
		WELTALLCORE_API void StartConsole(const FGameRun& Game);

		/** The game ran a frame (IGameRunView::Follow). */
		WELTALLCORE_API void Follow(FGameRun& Game, bool bNewProgram);

		/** Fills Frame with what the display shows of the game now. */
		WELTALLCORE_API void Capture(const FGameRun& Game, FDisplayFrame& Frame);

		/** Whether the menus draw past the 320 x 224 screen's edges where the display shows them. */
		void SetMenuDrawingAreaWide(bool bWide) { Menu.SetWideDrawingArea(bWide); }

	private:
		/** What the program running shows. */
		void CaptureProgram(const FGameRun& Game, FDisplayFrame& Frame);
		bool CaptureField(const FGameRun& Game, const FFieldProgram& Program, FDisplayFrame& Frame);
		bool CaptureWorldMap(const FGameRun& Game, const FWorldMapProgram& Program, FDisplayFrame& Frame);

		FNoticeDisplay Notice;
		/** The French translation's credits, which the field's file reading shows. */
		FNoticeDisplay Credits;
		FMovieDisplay Movie;
		FFieldDisplay Field;
		FMenuDisplay Menu;
		FWorldMapDisplay WorldMap;
		FBattleDisplay Battle;
		FBattlingDisplay Battling;
		FOverlayDisplay Overlays;
		/** What the last frame captured showed of the program, before the port's own marks and windows: what the screen holds. */
		FDisplayFrame Shown;
	};
}
