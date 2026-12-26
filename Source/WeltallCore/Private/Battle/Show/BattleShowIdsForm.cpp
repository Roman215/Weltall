#include "Battle/BattleContext.h"
#include "Battle/Show/BattleShow.h"
#include "Battle/Show/BattleShowLoad.h"
#include "Battle/Show/BattleShowPlayback.h"

namespace Weltall
{
	namespace
	{
		constexpr int32 AddMode = 1;
		constexpr uint8 White = 0xFF;
		/** On foot, as Fei becomes Id: the screen to white and held there, back from it, and how long his arm stays raised. */
		constexpr int32 SlowWhiteFrames = 20;
		constexpr int32 SlowHoldFrames = 24;
		constexpr int32 SlowClearFrames = 20;
		constexpr int32 PoseFrames = 36;
		/** Every other change: a flash. */
		constexpr int32 QuickWhiteFrames = 4;
		constexpr int32 QuickClearFrames = 8;
	}

	void FBattlePlayback::ChangeForm(int32 Slot)
	{
		CallFromRules(EPlayRoutine::ChangeForm, Slot);
	}

	void FBattlePlayback::ChangeGearForm(int32 Slot)
	{
		CallFromRules(EPlayRoutine::ChangeGearForm, Slot);
	}

	void FBattlePlayback::Whiten(bool bWhite, int32 Frames)
	{
		const uint8 Level = bWhite ? White : 0;
		// A fade's step is two frames.
		Show.Fade.Start(Frames / 2, AddMode, Level, Level, Level, true);
	}

	void FBattlePlayback::RefreshPortraits()
	{
		if (Show.Hud != nullptr)
		{
			Show.Hud->PlayMenuCue(EBattleMenuCue::Portraits, 0, 0);
		}
	}

	EShowFlow FBattlePlayback::RunChangeForm(FShowRoutine& Routine)
	{
		const int32 Slot = Routine.Value;
		const bool bBecomesId = Show.Context->IdsForm.bOnFoot;
		switch (Routine.Resume)
		{
		case 0:
			Show.FrameSlots(1u << Slot);
			// The attack file in memory may be the form's he leaves.
			return Call(Routine, 1, EPlayRoutine::WaitLoads);
		case 1:
			Whiten(true, bBecomesId ? SlowWhiteFrames : QuickWhiteFrames);
			Routine.Other = bBecomesId ? SlowHoldFrames : QuickWhiteFrames;
			Routine.Resume = 2;
			return EShowFlow::Frame;
		case 2:
			if (--Routine.Other > 0)
			{
				return EShowFlow::Frame;
			}
			Show.Load->ChangeFeisSprite(Slot);
			RefreshPortraits();
			if (FSprite* Sprite = SlotSprite(Slot))
			{
				Show.Sprites.SetAnimation(*Sprite, bBecomesId ? CastAnimation : PoseAnimations[0]);
			}
			Whiten(false, bBecomesId ? SlowClearFrames : QuickClearFrames);
			Routine.Other = bBecomesId ? PoseFrames : QuickClearFrames;
			Routine.Resume = 3;
			return EShowFlow::Frame;
		case 3:
			if (--Routine.Other > 0)
			{
				return EShowFlow::Frame;
			}
			if (FSprite* Sprite = SlotSprite(Slot); Sprite != nullptr && bBecomesId)
			{
				Show.Sprites.SetAnimation(*Sprite, PoseAnimations[0]);
			}
			return EShowFlow::Done;
		default:
			return EShowFlow::Done;
		}
	}

	EShowFlow FBattlePlayback::RunChangeGearForm(FShowRoutine& Routine)
	{
		const int32 Slot = Routine.Value;
		switch (Routine.Resume)
		{
		case 0:
			Show.FrameSlots(1u << Slot);
			return Call(Routine, 1, EPlayRoutine::WaitLoads);
		case 1:
			Whiten(true, QuickWhiteFrames);
			Routine.Other = QuickWhiteFrames;
			Routine.Resume = 2;
			return EShowFlow::Frame;
		case 2:
			if (--Routine.Other > 0)
			{
				return EShowFlow::Frame;
			}
			Show.Objects.ChangeGearDress(Slot);
			RefreshPortraits();
			Whiten(false, QuickClearFrames);
			Routine.Other = QuickClearFrames;
			Routine.Resume = 3;
			return EShowFlow::Frame;
		case 3:
			return --Routine.Other > 0 ? EShowFlow::Frame : EShowFlow::Done;
		default:
			return EShowFlow::Done;
		}
	}
}
