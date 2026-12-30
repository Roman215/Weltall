#include "Game/GameRun.h"

#include "Achievements/Achievements.h"
#include "Game/AchievementBanner.h"
#include "Game/BattleGameProgram.h"
#include "Game/DeathblowListScreen.h"
#include "Game/GameLoop.h"
#include "Game/GamePace.h"
#include "Game/GameSession.h"
#include "Game/KernelState.h"
#include "Game/MessageLogScreen.h"
#include "Game/SaveState.h"
#include "Game/SaveStateSlots.h"
#include "Game/StateNotice.h"
#include "Graphics/Texture.h"
#include "Sound/GameSoundSession.h"
#include "Text/MessageLog.h"

namespace Weltall
{
	void FGameRun::PressPortKey(EControlAction Action)
	{
		if (Action == EControlAction::MessageLog)
		{
			ToggleMessageLog();
			return;
		}
		if (Action == EControlAction::DeathblowList)
		{
			ToggleDeathblowList();
			return;
		}
		if (Action == EControlAction::SpeedUp || Action == EControlAction::SlowDown)
		{
			StepSpeed(Action == EControlAction::SpeedUp);
			return;
		}
		if (StateSlots == nullptr || !Console || !GameLoop || HoldsGame())
		{
			return;
		}
		switch (Action)
		{
		case EControlAction::SaveState:
			if (!HasStopped())
			{
				const FSaveStateTold Told = StateSlots->Save(*GameLoop, *Console);
				if (Told.bSaved && Achievements != nullptr)
				{
					Achievements->SaveProgress(StateSlots->File(StateSlots->Chosen()));
				}
				Tell(Told);
			}
			break;
		case EControlAction::LoadState:
			LoadState();
			break;
		case EControlAction::NextStateSlot:
			Tell(StateSlots->Step(1));
			break;
		case EControlAction::PreviousStateSlot:
			Tell(StateSlots->Step(-1));
			break;
		default:
			break;
		}
	}

	void FGameRun::LoadState()
	{
		FSaveStateTold Told;
		const std::optional<FSaveState> State = StateSlots->Read(Told);
		if (!State)
		{
			Tell(Told);
			return;
		}
		// Asked of the running console first: a disc it was not given is looked for, and kept for the next.
		if (!Console->HasDisc(State->Kernel.Disc))
		{
			Tell({StateSlots->NeedsDisc(State->Kernel.Disc), {}});
			return;
		}
		if (const std::optional<FError> Unloaded = Start(std::nullopt, &*State))
		{
			// The console that held the state runs nothing: it powers on afresh, as a reset starts it.
			Tell({StateSlots->OtherFiles(), Unloaded->Message});
			if (const std::optional<FError> Unstarted = Start(std::nullopt))
			{
				Stop(*Unstarted);
			}
			return;
		}
		if (Achievements != nullptr)
		{
			Achievements->LoadProgress(StateSlots->File(StateSlots->Chosen()));
		}
		Report(EReport::Note, "Save state slot " + std::to_string(StateSlots->Chosen()) + " loaded");
		Tell({StateSlots->Loaded(), {}});
	}

	void FGameRun::Tell(const FSaveStateTold& Told)
	{
		if (!Told.Why.empty())
		{
			Report(EReport::Warning, Told.Line + ": " + Told.Why);
		}
		StateNotice->Show(Told.Line);
	}

	void FGameRun::FollowAchievements()
	{
		if (Achievements == nullptr)
		{
			return;
		}
		if (const int32 Number = Console->DiscNumber(); Number != AchievementsDisc)
		{
			const FIso9660* const Inserted = DiscIdentity.DiscNumber == Number + 1 ? Setup.Disc : Setup.OtherDisc;
			if (Inserted != nullptr)
			{
				AchievementsDisc = Number;
				Achievements->InsertDisc(*Inserted);
			}
		}
		if (Console->TakeGameLoaded())
		{
			Achievements->ForgetProgress();
		}
		Achievements->Follow(*GameLoop, *Console, HeldPerVblank);
	}

	void FGameRun::UpdateAchievements(double DeltaSeconds)
	{
		FAchievementBanner& Banner = *AchievementBanner;
		Banner.Advance(DeltaSeconds);
		if (Achievements == nullptr)
		{
			return;
		}
		Achievements->Update(DeltaSeconds);
		while (std::optional<FAchievementNotice> Unlocked = Achievements->TakeNotice())
		{
			if (Settings().bAchievementMessages)
			{
				Banner.Show(Unlocked->Title, Unlocked->Points, Unlocked->Badge);
			}
			if (Settings().bAchievementSound && Console)
			{
				Console->Sound().Sound()->PlayUnlockChime();
			}
		}
		if (const std::string Wanted = Banner.WantedPicture(); !Wanted.empty())
		{
			if (const FImageRgba8* const Picture = Achievements->Badge(Wanted))
			{
				Banner.SetPicture(*Picture);
			}
		}
	}

	void FGameRun::ToggleMessageLog()
	{
		if (LogScreen)
		{
			LogScreen.reset();
			HeldThroughScreen = LastHeld;
			return;
		}
		if (!Console || !GameLoop || HasStopped() || HoldsGame())
		{
			return;
		}
		const FMesResident& Text = Console->Text();
		LogScreen = std::make_unique<FMessageLogScreen>(*MessageLog, Text.Font, Text.TextClut, Console->Kernel().WindowColour);
		LogWheel = 0.0f;
	}

	void FGameRun::StepSpeed(bool bFaster)
	{
		if (!Console || !GameLoop || HasStopped() || HoldsGame())
		{
			return;
		}
		const FPlayerSettings& Settings = Console->Settings();
		// With a key for one way alone the speeds go round, or it would leave the player at the last.
		const bool bRound = Settings.Controls.Keys(bFaster ? EControlAction::SlowDown : EControlAction::SpeedUp).empty();
		const int32 Steps = bFaster ? 1 : -1;
		if (IsBattleFought(*GameLoop))
		{
			Console->BattleSpeed() = StepBattleSpeed(Console->BattleSpeed(), Steps, bRound);
		}
		else if (CanFastForwardExploration(*GameLoop, Settings))
		{
			GameLoop->SetExplorationSpeed(StepBattleSpeed(GameLoop->ExplorationSpeed(), Steps, bRound));
		}
	}

	void FGameRun::ToggleDeathblowList()
	{
		if (DeathblowScreen)
		{
			DeathblowScreen.reset();
			HeldThroughScreen = LastHeld;
			return;
		}
		const FBattleGameProgram* const Battle = Console && GameLoop && !HasStopped() && !HoldsGame() ? Loop()->Battle() : nullptr;
		if (Battle != nullptr)
		{
			DeathblowScreen = Battle->OpenDeathblowList();
		}
	}

	bool FGameRun::UpdateHeldScreen(double DeltaSeconds, FPadState Held)
	{
		if (LogScreen)
		{
			if (!LogScreen->Update(DeltaSeconds, Held))
			{
				LogScreen.reset();
			}
			return true;
		}
		if (DeathblowScreen)
		{
			if (!DeathblowScreen->Update(Held))
			{
				DeathblowScreen.reset();
			}
			return true;
		}
		return false;
	}
}
