#include "Game/GameStaging.h"

#include "Battle/BattleRuntime.h"
#include "Field/EventContext.h"
#include "Game/BattleGameProgram.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Game/GameSession.h"
#include "Game/GameState.h"

namespace Weltall
{
	namespace
	{
		FEventContext* RunningField(FGameLoop* Loop)
		{
			FFieldProgram* Field = Loop != nullptr ? Loop->Field() : nullptr;
			return Field != nullptr ? &Field->Runtime().Context() : nullptr;
		}
	}

	bool RequestMenu(FGameLoop* Loop, uint8 Mode, uint8 Parameter)
	{
		FEventContext* Context = RunningField(Loop);
		if (Context == nullptr)
		{
			return false;
		}
		Context->MenuRequest = Mode;
		Context->MenuProgramParam = Parameter;
		return true;
	}

	bool RequestBattle(FGameLoop* Loop, uint8 Formation, uint8 Kind)
	{
		FEventContext* Context = RunningField(Loop);
		if (Context == nullptr)
		{
			return false;
		}
		Context->bBattleRequested = true;
		Context->Requests.bScriptedBattle = true;
		Context->Requests.bLeavingField = true;
		Context->Requests.BattleKind = Kind;
		Context->Encounters.Formation = Formation;
		return true;
	}

	bool RequestWorldMap(FGameLoop* Loop, FGameState& State, uint16 Place, uint16 Entrance, uint16 CameraYaw, uint16 Scene)
	{
		FEventContext* Context = RunningField(Loop);
		if (Context == nullptr)
		{
			return false;
		}
		Context->Requests.bWorldMap = true;
		State.SetWorldMapPlace(Place, Entrance, CameraYaw, Scene);
		Context->bFrameVariablesFrozen = true;
		return true;
	}

	bool RequestArena(FGameLoop* Loop, const std::array<uint8, 6>& Match)
	{
		FEventContext* Context = RunningField(Loop);
		if (Context == nullptr)
		{
			return false;
		}
		Context->Requests.BattlingParameters = Match;
		Context->Requests.bLeavingField = true;
		Context->Requests.bBattling = true;
		return true;
	}

	void ShowChapterCard(FGameSession& Session, int32 Chapter, int32 Subtitle)
	{
		// A subtitle's card comes once its chapter's has been seen.
		Subtitle != 0 ? Session.ChapterCard().Know(Chapter) : Session.ChapterCard().Reset();
		Session.ChapterCard().Advance(Chapter, Subtitle, true, 0);
	}

	std::optional<int32> WaitingMessageGlyphs(const FGameLoop* Loop)
	{
		if (Loop == nullptr)
		{
			return std::nullopt;
		}
		if (const FFieldProgram* Field = Loop->Field())
		{
			for (const FFieldMessageWindow& Window : Field->Runtime().Context().Messages.Windows)
			{
				if (Window.bOpen && Window.bTextWaits && Window.Text)
				{
					return MesShownGlyphs(*Window.Text);
				}
			}
		}
		if (const FBattleGameProgram* Battle = Loop->Battle())
		{
			const FBattleEventWork& Event = Battle->Runtime().Context().Event;
			if (Event.bKeyWait && Event.Text)
			{
				return MesShownGlyphs(*Event.Text);
			}
		}
		return std::nullopt;
	}
}
