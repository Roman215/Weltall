#include "Display/GameDisplay.h"

#include "Game/BattleGameProgram.h"
#include "Game/BattlingGameProgram.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Game/GamePace.h"
#include "Game/GameRun.h"
#include "Game/GameSession.h"
#include "Game/MovieProgram.h"
#include "Game/WorldMapProgram.h"
#include "Menu/MenuGameMenus.h"
#include "Menu/MenuUpdates.h"

#include <utility>

namespace Weltall
{
	FGameDisplay::FGameDisplay(IDisplayDevice& Device, std::string InVersion)
		: Notice(Device), Credits(Device), Movie(Device), Field(Device), Menu(Device), WorldMap(Device), Battle(Device), Battling(Device),
		  Overlays(Device, std::move(InVersion))
	{
	}

	void FGameDisplay::StartConsole(const FGameRun& Game)
	{
		Menu.SetJapaneseCommands(Game.Identity().bJapaneseCommands);
		Battle.SetJapaneseCommands(Game.Identity().bJapaneseCommands);
		Notice.Reset();
		Credits.Reset();
	}

	void FGameDisplay::Follow(FGameRun& Game, bool bNewProgram)
	{
		FGameLoop& Loop = *Game.Loop();
		const FFieldRenderOptions& Options = Game.Settings().Field;
		if (const FBootNotice* BootNotice = Loop.Notice())
		{
			Notice.Follow(*BootNotice);
		}
		if (bNewProgram)
		{
			Movie.Reset();
		}
		if (const FMovieProgram* Program = Loop.Movie(); Program != nullptr && Program->Player() != nullptr)
		{
			Movie.Follow(*Program->Player(), Options.MovieFilter);
		}
		if (const FFieldProgram* Program = Loop.Field())
		{
			Field.Follow(*Program, Options, Game.ButtonGlyphs(), bNewProgram, Shown);
			if (const FBootNotice* FieldCredits = Program->Credits())
			{
				Credits.Follow(*FieldCredits);
			}
			else
			{
				Credits.Reset();
			}
		}
		if (FWorldMapProgram* Program = Loop.WorldMap())
		{
			if (bNewProgram)
			{
				Program->SetCulling(WorldMapOptionsOf(Options).Culling);
			}
			WorldMap.Follow(*Program, WorldMapOptionsOf(Options), bNewProgram, Shown);
		}
		if (const FBattleGameProgram* Program = Loop.Battle())
		{
			Battle.Follow(*Program, Options, bNewProgram, Shown);
		}
		if (const FBattlingGameProgram* Program = Loop.Battling())
		{
			Battling.Follow(*Program, WorldMapOptionsOf(Options), bNewProgram);
		}
		if (const FMenuProgram* Running = Game.Menus().Running())
		{
			if (const std::optional<FError> Error = Menu.Follow(*Running, Options))
			{
				Game.Report(EReport::Error, "The gear shop's gear cannot be drawn: " + Error->Message);
			}
		}
		else
		{
			Menu.Reset();
		}
	}

	void FGameDisplay::Capture(const FGameRun& Game, FDisplayFrame& Frame)
	{
		Frame.Clear();
		CaptureProgram(Game, Frame);
		Shown = Frame;
		const FGameSession* Session = Game.Session();
		if (Session == nullptr)
		{
			return;
		}
		const FMesFont& Font = Session->Text().Font;
		if (const FGameLoop* Loop = Game.Loop())
		{
			Overlays.AddSpeedMark(ActiveGameSpeed(*Loop, Session->Settings()), Font, Frame);
		}
		Overlays.AddStateNotice(Game.Notice(), Font, Frame);
		Overlays.AddAchievementBanner(Game.UnlockBanner(), Font, Frame);
		Overlays.AddMessageLog(Game.OpenMessageLog(), Game.ButtonGlyphs(), Frame);
		if (const FDeathblowListScreen* List = Game.OpenDeathblowList())
		{
			Battle.AddDeathblowList(*List, *Game.Loop()->Battle(), Game.ButtonGlyphs(), Frame);
		}
	}

	void FGameDisplay::CaptureProgram(const FGameRun& Game, FDisplayFrame& Frame)
	{
		const FGameLoop* Loop = Game.Loop();
		if (Loop == nullptr)
		{
			return;
		}
		const float Alpha = Game.FrameAlpha();
		const FFieldRenderOptions& Options = Game.Settings().Field;
		if (Loop->Stage() == EGameLoopStage::Boot)
		{
			Notice.Capture(Alpha, Frame);
		}
		else if (Loop->Movie() != nullptr)
		{
			Movie.Capture(FMovieProgram::Screen, FMovieProgram::Window, Frame);
		}
		else if (const FFieldProgram* FieldProgram = Loop->Field())
		{
			CaptureField(Game, *FieldProgram, Frame);
		}
		else if (const FWorldMapProgram* WorldMapProgram = Loop->WorldMap())
		{
			CaptureWorldMap(Game, *WorldMapProgram, Frame);
		}
		else if (const FBattleGameProgram* BattleProgram = Loop->Battle())
		{
			Battle.Capture(*BattleProgram, Options, Game.ButtonGlyphs(), Alpha, Frame);
		}
		else if (const FBattlingGameProgram* BattlingProgram = Loop->Battling())
		{
			Battling.Capture(*BattlingProgram, WorldMapOptionsOf(Options), Game.ButtonGlyphs(), Alpha, Frame);
		}
	}

	bool FGameDisplay::CaptureField(const FGameRun& Game, const FFieldProgram& Program, FDisplayFrame& Frame)
	{
		const float Alpha = Game.FrameAlpha();
		const FFieldRenderOptions& Options = Game.Settings().Field;
		const FGameSession& Session = *Game.Session();
		if (Program.Credits() != nullptr && Credits.Capture(Alpha, Frame))
		{
			return true;
		}
		IMenuUpdates* Updates = Game.Menus().Updates();
		const bool bNewer = Updates != nullptr && Updates->News().State == EUpdateState::Newer;
		// A menu the field runs is drawn over the field's last picture, standing still, the title's mark part of it.
		if (Game.Menus().Running() != nullptr && Menu.HasFrame())
		{
			if (Menu.IsOverPicture() && Field.CaptureStill(Program, Options, Frame))
			{
				Overlays.AddTitleMark(Session, Program, bNewer, true, Frame);
			}
			Menu.Capture(Options, Game.ButtonGlyphs(), Alpha, Frame);
			return true;
		}
		if (!Field.Capture(Program, Options, Game.ButtonGlyphs(), Alpha, Frame))
		{
			return false;
		}
		Overlays.AddChapterCard(Session, Frame);
		Overlays.AddTitleMark(Session, Program, bNewer, false, Frame);
		return true;
	}

	bool FGameDisplay::CaptureWorldMap(const FGameRun& Game, const FWorldMapProgram& Program, FDisplayFrame& Frame)
	{
		const float Alpha = Game.FrameAlpha();
		const FWorldMapRenderOptions Options = WorldMapOptionsOf(Game.Settings().Field);
		// A menu the world map runs is drawn over the map's last picture, standing still.
		if (Game.Menus().Running() != nullptr && Menu.HasFrame())
		{
			if (Menu.IsOverPicture())
			{
				WorldMap.CaptureStill(Program, Options, Frame);
				Frame.Screen = MenuScreenSize;
			}
			Menu.Capture(Game.Settings().Field, Game.ButtonGlyphs(), Alpha, Frame);
			return true;
		}
		if (!WorldMap.Capture(Program, Options, Alpha, Shown, Frame))
		{
			return false;
		}
		Overlays.AddChapterCard(*Game.Session(), Frame);
		return true;
	}
}
