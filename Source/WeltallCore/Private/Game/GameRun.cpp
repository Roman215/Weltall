#include "Game/GameRun.h"

#include "Achievements/Achievements.h"
#include "Field/FieldPlayerCamera.h"
#include "Game/AchievementBanner.h"
#include "Game/BattlingGameProgram.h"
#include "Game/DeathblowListScreen.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Game/GamePace.h"
#include "Game/GameSession.h"
#include "Game/MessageLogScreen.h"
#include "Game/SaveState.h"
#include "Game/SaveStateSlots.h"
#include "Game/StateNotice.h"
#include "Game/WorldMapProgram.h"
#include "Input/GamePads.h"
#include "Media/GameFileIndex.h"
#include "Media/Iso9660.h"
#include "Media/PsxExecutable.h"
#include "Menu/MenuDeviceFiles.h"
#include "Menu/MenuGameMenus.h"
#include "Mods/ExpansionMods.h"
#include "Story/ExpansionTrials.h"
#include "Story/StoryLibrary.h"
#include "Text/MessageLog.h"
#include "Timing/PsxTiming.h"

#include <algorithm>
#include <utility>

namespace Weltall
{
	namespace
	{
		/** The most vertical blanks a frame of the game lasts: a skipped movie's fade. */
		constexpr std::size_t MostVblanksPerFrame = 8;

		/** What the Disc 2 expansions of the Mods folder came to as they were read. */
		void ReportExpansions(const FStoryLibrary& Story, const FReportLine& Report)
		{
			for (const FStoryLibrary::FExpansion& Expansion : Story.Expansions())
			{
				const std::string Folder = "Mods/" + Expansion.Mod.Folder;
				if (Expansion.bUnchanged)
				{
					Report(EReport::Note, "Disc 2 in " + Folder + " is as Export Disc 2 wrote it: it plays as the original until one of its files is edited");
				}
				else if (Expansion.Problem)
				{
					Report(EReport::Warning, "The Disc 2 expansion in " + Folder + " cannot be played: " + Expansion.Problem->Message);
				}
				else
				{
					Report(EReport::Note, "Disc 2 expansion found: " + Expansion.Mod.Info.Name + ", in " + Folder + " ("
						+ std::to_string(Expansion.Packs->DocumentCount() - Story.Own().DocumentCount()) + " documents)");
				}
			}
		}
	}

	FGameRun::FGameRun(FGameRunSetup InSetup, IGameRunView& InView)
		: Setup(std::move(InSetup)), View(InView), ExpansionTrials(std::make_unique<FExpansionTrials>(Setup.Report)), MessageLog(std::make_unique<FMessageLog>()),
		  Vblanks(PsxTiming::FrameSeconds), StateNotice(std::make_unique<FStateNotice>()), AchievementBanner(std::make_unique<FAchievementBanner>())
	{
		HeldPerVblank.reserve(MostVblanksPerFrame);
		SecondHeldPerVblank.reserve(MostVblanksPerFrame);
	}

	FGameRun::~FGameRun() = default;

	std::optional<FError> FGameRun::PowerOn()
	{
		if (std::optional<FError> Unread = ReadFiles())
		{
			return Unread;
		}
		return Start(std::nullopt);
	}

	std::optional<FError> FGameRun::EnterField(uint16 Number, FStateStaged Staged)
	{
		if (std::optional<FError> Unread = ReadFiles())
		{
			return Unread;
		}
		StateStaged = std::move(Staged);
		return Start(Number);
	}

	std::optional<FError> FGameRun::ReadFiles()
	{
		auto Read = ReadBootExecutable(*Setup.Disc);
		auto Identified = IdentifyDisc(*Setup.Disc);
		if (!Read || !Identified)
		{
			return MakeError("the disc's program cannot be read");
		}
		auto FileIndex = FGameFileIndex::Read(*Read);
		if (!FileIndex)
		{
			return MakeError("the disc's file index cannot be read: " + FileIndex.Error().Message);
		}
		if (Setup.OtherDisc != nullptr)
		{
			if (std::optional<FError> Unread = ReadOtherDisc())
			{
				return Unread;
			}
		}
		auto Documents = Setup.ReadStory();
		if (!Documents)
		{
			return MakeError("the port's story cannot be read: " + Documents.Error().Message);
		}
		Report(EReport::Note, "Story documents read: " + std::to_string(Documents->DocumentCount()));
		Story = std::make_unique<FStoryLibrary>(std::move(*Documents), FindExpansionMods(Setup.ModsFolder));
		ReportExpansions(*Story, Setup.Report);
		Executable = std::make_unique<FPsxExecutable>(std::move(*Read));
		Index = std::make_unique<FGameFileIndex>(std::move(*FileIndex));
		DiscIdentity = *Identified;
		GameMenus = std::make_unique<FMenuGameMenus>(*Executable);
		GameMenus->SetExampleScenes(Setup.CopyExampleScenes);
		return std::nullopt;
	}

	std::optional<FError> FGameRun::Start(std::optional<uint16> FieldMap, const FSaveState* State)
	{
		// The old console goes before its sound does; the new one keeps what the player chose on the old.
		if (Console)
		{
			Setup.Settings = Console->Settings();
		}
		DeathblowScreen.reset();
		GameLoop.reset();
		Console.reset();
		FGameSoundSession* Sound = Setup.StartSound();
		if (Sound == nullptr)
		{
			return MakeError("the game's sound cannot start");
		}
		auto Started = FGameSession::PowerOn(Setup.Disc->Image(), *Index, *Executable, DiscIdentity, *Sound);
		if (!Started)
		{
			return Started.Error();
		}
		Console = std::move(*Started);
		GiveDiscs();
		Console->SetSettings(Setup.Settings);
		Console->SetPerfectWorksSubtitles(PerfectWorksSubtitles, bPerfectWorksInUse);
		Console->SetLanguages(Languages);
		RefreshVoiceDiscs();
		if (!Setup.bStopsAtUnreached)
		{
			Console->Unreached().bStops = false;
		}
		Console->SetButtonGlyphs(Glyphs);
		Console->SetSaves(Saves);
		Console->SetMessageLog(MessageLog.get());
		Console->SetMenus(GameMenus.get());
		Console->SetStoryLibrary(Story.get());
		TryExpansions();
		if (FieldMap && StateStaged)
		{
			StateStaged(*Console);
		}
		auto Loop = State != nullptr ? LoadSaveState(*Console, *State)
			: FieldMap				 ? FGameLoop::EnterField(*Console, *FieldMap)
									 : FGameLoop::PowerOn(*Console, *Executable);
		if (!Loop)
		{
			return Loop.Error();
		}
		GameLoop = std::move(*Loop);
		HeldPerVblank.clear();
		SecondHeldPerVblank.clear();
		ProgramRuns = -1;
		if (Achievements != nullptr)
		{
			Achievements->StartConsole();
		}
		View.StartConsole();
		View.Follow(true);
		return std::nullopt;
	}

	void FGameRun::Report(EReport Kind, const std::string& Line) const
	{
		Setup.Report(Kind, Line);
	}

	void FGameRun::Stop(const FError& Error)
	{
		Report(EReport::Error, "The game stopped: " + Error.Message);
		if (Stopped)
		{
			Stopped(Error);
		}
	}

	void FGameRun::Update(double DeltaSeconds, FPadState Held)
	{
		StateNotice->Advance(DeltaSeconds);
		UpdateAchievements(DeltaSeconds);
		ExpansionTrials->Take();
		if (Console)
		{
			if (FToldLine Told = Console->TakeTold(); !Told.Line.empty())
			{
				Tell({std::move(Told.Line), std::move(Told.Why)});
			}
		}
		LastHeld = Held.Buttons;
		if (UpdateHeldScreen(DeltaSeconds, Held))
		{
			HeldThroughScreen = Held.Buttons;
			return;
		}
		// The buttons that closed the screen reach the game once let go.
		HeldThroughScreen &= Held.Buttons;
		Held.Buttons &= static_cast<uint16>(~HeldThroughScreen);
		Held.StickButtons &= static_cast<uint16>(~HeldThroughScreen);
		if (!GameLoop || HasStopped())
		{
			return;
		}
		Latch.Sample(Held);
		FollowAddedDiscs();
		const int32 Pace = GamePace(*GameLoop, Console->Settings());
		const int32 Runs = GameLoop->ProgramRuns();
		Console->SetPace(Pace);
		const int32 Due = Vblanks.Advance(DeltaSeconds, Pace);
		for (int32 Vblank = 0; Vblank < Due && GameLoop && !HasStopped(); ++Vblank)
		{
			HeldPerVblank.push_back(Latch.TakeForTick());
			SecondHeldPerVblank.push_back(SecondLatch.TakeForTick());
			if (static_cast<int32>(HeldPerVblank.size()) >= GameLoop->VblanksPerFrame())
			{
				RunFrame();
				// Extra ticks from fast-forward must not spill into a different program or a normal-speed screen.
				if (Pace > 1 && GameLoop && (GameLoop->ProgramRuns() != Runs || GamePace(*GameLoop, Console->Settings()) == 1))
				{
					break;
				}
			}
		}
		KeepPlayedSettings();
	}

	void FGameRun::RunFrame()
	{
		Console->SetSecondPad(SecondHeldPerVblank);
		SecondHeldPerVblank.clear();
		if (std::optional<FError> Error = GameLoop->Frame(HeldPerVblank))
		{
			Stop(*Error);
		}
		for (const std::string& Case : Console->Unreached().TakeNoted())
		{
			Report(EReport::Warning, "The game carried on past a case no script reaches: " + Case);
		}
		FollowAchievements();
		HeldPerVblank.clear();
		if (GameLoop->Stage() == EGameLoopStage::SoftReset)
		{
			Report(EReport::Note, "The console starts again");
			if (std::optional<FError> Error = Start(std::nullopt))
			{
				Stop(*Error);
			}
			return;
		}
		const bool bNewProgram = GameLoop->ProgramRuns() != ProgramRuns;
		ProgramRuns = GameLoop->ProgramRuns();
		if (bNewProgram && GameLoop->Stage() == EGameLoopStage::Program)
		{
			Report(EReport::Note, std::string("Now running ") + GameProgramName(GameLoop->Program()));
		}
		View.Follow(bNewProgram);
	}

	void FGameRun::KeepPlayedSettings()
	{
		if (!Console)
		{
			return;
		}
		const FPlayerSettings& Played = Console->Settings();
		FPlayerSettings& Kept = Setup.Settings;
		if (Played.VoiceLanguage != Kept.VoiceLanguage)
		{
			Kept.VoiceLanguage = Played.VoiceLanguage;
			RefreshVoiceDiscs();
		}
		if (CameraMoved && (Played.Camera != Kept.Camera || Played.WorldMapCamera != Kept.WorldMapCamera))
		{
			Kept.Camera = Played.Camera;
			Kept.WorldMapCamera = Played.WorldMapCamera;
			CameraMoved(Kept.Camera, Kept.WorldMapCamera);
		}
		if (Played.BattleSpeed != Kept.BattleSpeed)
		{
			Kept.BattleSpeed = Played.BattleSpeed;
			if (BattleSpeedStepped)
			{
				BattleSpeedStepped(Kept.BattleSpeed);
			}
		}
	}

	void FGameRun::SetPads(const FGamePads& Pads)
	{
		SecondLatch.Sample(Pads.bSecondConnected ? Pads.SecondHeld : FPadState{});
		if (Console)
		{
			FKernelPad& Pad = Console->Pad();
			Pad.SetConnected(Pads.bConnected, 0);
			Pad.SetMotor(0, Pads.bMotor);
			Pad.SetConnected(Pads.bSecondConnected, 1);
			Pad.SetMotor(1, Pads.bSecondConnected);
		}
	}

	bool FGameRun::ReadsSecondPad() const
	{
		const FBattlingGameProgram* Arena = GameLoop && !HasStopped() ? Loop()->Battling() : nullptr;
		return Arena != nullptr && Arena->ReadsSecondPad();
	}

	std::array<bool, 2> FGameRun::Motors() const
	{
		if (!Console || !GameLoop || HasStopped() || HoldsGame())
		{
			return {};
		}
		return {Console->Vibration().IsOn(0), Console->Vibration().IsOn(1)};
	}

	void FGameRun::AddViewInput(const FFieldViewInput& Input)
	{
		if (LogScreen)
		{
			// Each of the wheel's notches a few lines.
			constexpr int32 LinesPerNotch = 3;
			LogWheel += Input.Wheel;
			const int32 Notches = static_cast<int32>(LogWheel);
			LogScreen->Scroll(Notches * LinesPerNotch);
			LogWheel -= static_cast<float>(Notches);
			return;
		}
		LogWheel = 0.0f;
		if (!GameLoop || HasStopped() || HoldsGame())
		{
			return;
		}
		if (FFieldProgram* Field = GameLoop->Field())
		{
			Field->AddViewInput(Input);
		}
		else if (FWorldMapProgram* WorldMap = GameLoop->WorldMap())
		{
			WorldMap->AddViewInput(Input);
		}
	}

	bool FGameRun::UsesShouldersForSpeed() const
	{
		return GameLoop && Console && CanFastForwardExploration(*GameLoop, Console->Settings());
	}

	float FGameRun::FrameAlpha() const
	{
		if (!GameLoop || HasStopped())
		{
			return 1.0f;
		}
		return std::clamp((static_cast<float>(HeldPerVblank.size()) + Vblanks.Alpha()) / static_cast<float>(GameLoop->VblanksPerFrame()), 0.0f, 1.0f);
	}

	void FGameRun::ApplySettings(const FPlayerSettings& InSettings)
	{
		const bool bDiscFolderChanged = InSettings.DiscFolder != Setup.Settings.DiscFolder;
		Setup.Settings = InSettings;
		if (GameLoop && !InSettings.Balance.bExplorationFastForward)
		{
			GameLoop->ResetExplorationSpeed();
		}
		if (Console)
		{
			Console->SetSettings(InSettings);
		}
		if (bDiscFolderChanged)
		{
			// A voice disc in the folder chosen is heard at once.
			RefreshVoiceDiscs();
		}
	}

	const FPlayerSettings& FGameRun::Settings() const
	{
		return Console ? Console->Settings() : Setup.Settings;
	}

	void FGameRun::SetButtonGlyphs(const IButtonGlyphs* InGlyphs)
	{
		Glyphs = InGlyphs;
		if (Console)
		{
			Console->SetButtonGlyphs(InGlyphs);
		}
	}

	void FGameRun::SetSaves(FSaveStore* InSaves)
	{
		Saves = InSaves;
		if (Console)
		{
			Console->SetSaves(InSaves);
		}
	}

	void FGameRun::SetPerfectWorksSubtitles(std::array<const FPerfectWorksSubtitles*, 2> Subtitles, bool bInUse)
	{
		PerfectWorksSubtitles = Subtitles;
		bPerfectWorksInUse = bInUse;
		if (Console)
		{
			Console->SetPerfectWorksSubtitles(PerfectWorksSubtitles, bPerfectWorksInUse);
		}
	}

	void FGameRun::SetLanguages(FGameLanguages InLanguages)
	{
		Languages = std::move(InLanguages);
		if (Console)
		{
			Console->SetLanguages(Languages);
		}
	}

	bool FGameRun::HasStopped() const
	{
		return GameLoop && GameLoop->Stage() == EGameLoopStage::Stopped;
	}
}
