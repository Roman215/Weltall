#include "Game/GameRun.h"

#include "Game/GameLoop.h"
#include "Game/GameSession.h"
#include "Game/KernelState.h"
#include "Game/MessageLogScreen.h"
#include "Game/SaveState.h"
#include "Game/SaveStateSlots.h"
#include "Game/StateNotice.h"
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
		if (StateSlots == nullptr || !Console || !GameLoop || HoldsGame())
		{
			return;
		}
		switch (Action)
		{
		case EControlAction::SaveState:
			if (!HasStopped())
			{
				Tell(StateSlots->Save(*GameLoop, *Console));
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

	void FGameRun::ToggleMessageLog()
	{
		if (LogScreen)
		{
			LogScreen.reset();
			HeldThroughLog = LastHeld;
			return;
		}
		if (!Console || !GameLoop || HasStopped())
		{
			return;
		}
		const FMesResident& Text = Console->Text();
		LogScreen = std::make_unique<FMessageLogScreen>(*MessageLog, Text.Font, Text.TextClut, Console->Kernel().WindowColour);
		LogWheel = 0.0f;
	}
}
