#include "Screens/GameLoopScreen.h"

#include "Display/GameDisplay.h"
#include "DisplayScreenFrame.h"
#include "Rendering/GameDisplayDevice.h"
#include "Shell/GameModsSubsystem.h"
#include "Shell/GameVersion.h"
#include "Shell/PackagedContent.h"
#include "WeltallLog.h"

#include <filesystem>

namespace
{
	Weltall::FGameRunSetup GameSetup(const Weltall::FIso9660& Disc, FGameLoopScreen::FStartSound StartSound, const Weltall::FPlayerSettings& Settings)
	{
		Weltall::FGameRunSetup Setup;
		Setup.Disc = &Disc;
		Setup.Settings = Settings;
		Setup.StartSound = std::move(StartSound);
		Setup.ReadStory = []() { return Weltall::ReadStory(PackagedContent()); };
		Setup.ModsFolder = std::filesystem::path(*UGameModsSubsystem::ModsFolder());
		if (Weltall::HasExampleScenes(PackagedContent()))
		{
			Setup.CopyExampleScenes = [Mods = Setup.ModsFolder](bool bReplace) { return Weltall::CopyExampleScenes(PackagedContent(), Mods, bReplace, LogReport); };
		}
		Setup.bStopsAtUnreached = !UE_BUILD_SHIPPING;
		Setup.Report = LogReport;
		return Setup;
	}
}

struct FGameLoopScreen::FDisplay
{
	FGameDisplayDevice Device;
	Weltall::FGameDisplay Game{Device, TCHAR_TO_UTF8(*ProjectVersion())};
	FDisplayScreenFrames Frames;
};

Weltall::TResult<TSharedRef<FGameLoopScreen>> FGameLoopScreen::PowerOn(const Weltall::FIso9660& Disc, FStartSound StartSound,
	const Weltall::FPlayerSettings& Settings, const Weltall::FIso9660* OtherDisc)
{
	Weltall::FGameRunSetup Setup = GameSetup(Disc, MoveTemp(StartSound), Settings);
	Setup.OtherDisc = OtherDisc;
	TSharedRef<FGameLoopScreen> Screen = MakeShared<FGameLoopScreen>(MoveTemp(Setup));
	if (std::optional<Weltall::FError> Error = Screen->Game.PowerOn())
	{
		return MoveTemp(*Error);
	}
	return Screen;
}

Weltall::TResult<TSharedRef<FGameLoopScreen>> FGameLoopScreen::EnterField(const Weltall::FIso9660& Disc, FStartSound StartSound, uint16 Number,
	const Weltall::FPlayerSettings& Settings, Weltall::FGameRun::FStateStaged Staged)
{
	TSharedRef<FGameLoopScreen> Screen = MakeShared<FGameLoopScreen>(GameSetup(Disc, MoveTemp(StartSound), Settings));
	if (std::optional<Weltall::FError> Error = Screen->Game.EnterField(Number, MoveTemp(Staged)))
	{
		return MoveTemp(*Error);
	}
	return Screen;
}

FGameLoopScreen::FGameLoopScreen(Weltall::FGameRunSetup Setup) : Game(MoveTemp(Setup), *this), Display(MakeUnique<FDisplay>())
{
}

FGameLoopScreen::~FGameLoopScreen() = default;

void FGameLoopScreen::StartConsole()
{
	Display->Game.StartConsole(Game);
}

void FGameLoopScreen::Follow(bool bNewProgram)
{
	Display->Game.Follow(Game, bNewProgram);
}

TSharedRef<const IScreenFrame> FGameLoopScreen::CaptureFrame() const
{
	const TSharedRef<FDisplayScreenFrame> Next = Display->Frames.Take();
	Display->Game.Capture(Game, Next->Frame);
	return Next;
}

void FGameLoopScreen::SetMenuDrawingAreaWide(bool bWide)
{
	Display->Game.SetMenuDrawingAreaWide(bWide);
}
