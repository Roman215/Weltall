#include "Host/GameHost.h"

#include "Host/LogReport.h"

#include <utility>

namespace Weltall::Sdl
{
	FGameRunSetup FGameHost::SetupOf(const FIso9660& Disc, const FIso9660* OtherDisc, const FFiles& Files, FStartSound StartSound,
		const FPlayerSettings& Settings)
	{
		FGameRunSetup Setup;
		Setup.Disc = &Disc;
		Setup.OtherDisc = OtherDisc;
		Setup.Settings = Settings;
		Setup.StartSound = std::move(StartSound);
		Setup.ReadStory = [&Content = Files.Content]() { return ReadStory(Content); };
		Setup.ModsFolder = Files.Mods;
		if (HasExampleScenes(Files.Content))
		{
			Setup.CopyExampleScenes = [&Content = Files.Content, Mods = Files.Mods](bool bReplace) { return CopyExampleScenes(Content, Mods, bReplace, LogReport); };
		}
#ifdef NDEBUG
		Setup.bStopsAtUnreached = false;
#endif
		Setup.Report = LogReport;
		return Setup;
	}

	TResult<std::unique_ptr<FGameHost>> FGameHost::PowerOn(const FIso9660& Disc, const FIso9660* OtherDisc, const FFiles& Files, FStartSound StartSound,
		const FPlayerSettings& Settings, IDisplayDevice& DisplayDevice)
	{
		std::unique_ptr<FGameHost> Host(new FGameHost(SetupOf(Disc, OtherDisc, Files, std::move(StartSound), Settings), DisplayDevice));
		if (std::optional<FError> Error = Host->Game.PowerOn())
		{
			return std::move(*Error);
		}
		return Host;
	}

	TResult<std::unique_ptr<FGameHost>> FGameHost::EnterField(const FIso9660& Disc, const FIso9660* OtherDisc, const FFiles& Files, FStartSound StartSound,
		const FPlayerSettings& Settings, IDisplayDevice& DisplayDevice, uint16 Number, FGameRun::FStateStaged Staged)
	{
		std::unique_ptr<FGameHost> Host(new FGameHost(SetupOf(Disc, OtherDisc, Files, std::move(StartSound), Settings), DisplayDevice));
		if (std::optional<FError> Error = Host->Game.EnterField(Number, std::move(Staged)))
		{
			return std::move(*Error);
		}
		return Host;
	}

	FGameHost::FGameHost(FGameRunSetup Setup, IDisplayDevice& DisplayDevice) : Display(DisplayDevice, WELTALL_VERSION), Game(std::move(Setup), *this)
	{
	}

	FDisplayFrame FGameHost::Capture()
	{
		FDisplayFrame Frame;
		Display.Capture(Game, Frame);
		return Frame;
	}
}
