#include "App/SdlApp.h"

#include "Foundation/PathText.h"
#include "Host/GameHost.h"
#include "Host/GameServices.h"
#include "Host/HostNotices.h"
#include "Host/PlayerAssets.h"
#include "Input/GamePads.h"
#include "Kit/CrashReport.h"
#include "Kit/Dialogs.h"
#include "Kit/Gpu/WindowGpu.h"
#include "Kit/ProgramFolders.h"
#include "Media/GameFileIndex.h"
#include "Menu/MenuLanguage.h"
#include "Menu/MenuResources.h"
#include "Menu/OptionsText.h"
#include "Rendering/FrameRenderer.h"
#include "Rendering/GpuDisplayDevice.h"
#include "Textures/TextureModLibrary.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_timer.h>

#include <string_view>
#include <system_error>

namespace Weltall::Sdl
{
	namespace
	{
		constexpr const char* Title = "Weltall";

		/** How often the discs are looked for again where nobody is there to say when. */
		constexpr double LookAgainSeconds = 2.0;

		/** The folder -Games= names, else Games beside the program. */
		std::filesystem::path GamesFolderOf(int ArgumentCount, char** Arguments)
		{
			constexpr std::string_view Option = "-Games=";
			for (int Index = 1; Index < ArgumentCount; ++Index)
			{
				const std::string_view Argument = Arguments[Index];
				if (Argument.starts_with(Option))
				{
					return TextPath(Argument.substr(Option.size()));
				}
			}
			const std::filesystem::path Games = SdlKit::ProgramFolder() / "Games";
#if defined(SDL_PLATFORM_IOS)
			// The Files app shows the player only the folders that are there.
			std::error_code Error;
			std::filesystem::create_directories(Games, Error);
#endif
			return Games;
		}

		/** Where the player finds one of the program's files: its path, on iOS its place in the Files app. */
		std::filesystem::path PlaceOf(const std::filesystem::path& File)
		{
#if defined(SDL_PLATFORM_IOS)
			return std::filesystem::path("Files") / Title / File.lexically_relative(SdlKit::ProgramFolder());
#else
			return File;
#endif
		}

		/** What the player is told while no disc is there: with the buttons Choose folder, where bChooses, Look again and Exit. */
		std::string MissingText(const FPlayerFiles& Files, [[maybe_unused]] bool bChooses)
		{
#if defined(SDL_PLATFORM_IOS)
			return DiscsMissingInFilesText(Files.Discs);
#else
			const std::filesystem::path SettingsFile = Files.Settings.SettingsFile();
			return DiscsMissingText(Files.Discs, bChooses ? nullptr : &SettingsFile, false);
#endif
		}
	}

	std::unique_ptr<FSdlApp> FSdlApp::Start(int ArgumentCount, char** Arguments)
	{
		SDL_SetAppMetadata(Title, WELTALL_VERSION, "io.github.roman215.weltall");
		if (!SDL_Init(SDL_INIT_VIDEO))
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL cannot start: %s", SDL_GetError());
			return nullptr;
		}
		std::unique_ptr<FSdlApp> App(new FSdlApp(GamesFolderOf(ArgumentCount, Arguments)));
		SDL_Log("Weltall %s", WELTALL_VERSION);
		const std::filesystem::path& Log = App->Files.Log.File();
		SdlKit::ReportCrashes(Log, Title, GameCrashedText(PlaceOf(Log), PlaceOf(SdlKit::CrashDumpOf(Log)), WELTALL_VERSION));
		// The game is played without sound or gamepads all the same.
		for (const SDL_InitFlags Devices : {SDL_INIT_AUDIO, SDL_INIT_GAMEPAD})
		{
			if (!SDL_InitSubSystem(Devices))
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No %s here: %s", Devices == SDL_INIT_AUDIO ? "sound" : "gamepads", SDL_GetError());
			}
		}
		if (const std::optional<FError> Failed = App->OpenWindow())
		{
			App->Stopped(*Failed, false);
			App->TellStop();
			return nullptr;
		}
		return App;
	}

	FSdlApp::FSdlApp(const std::filesystem::path& Games)
		: Files(Games), Updates(Web, WELTALL_VERSION, [](const std::string& Line) { LogReport(EReport::Note, Line); }), Controls(Files.Settings.PlayedControls()),
		  Input(Controls)
	{
		if (Files.Settings.Settings().bCheckForUpdates && !SdlKit::IsUnattended())
		{
			Updates.Check();
		}
		if (!SdlKit::IsUnattended())
		{
			Achievements = std::make_unique<FAchievements>(Web, WELTALL_VERSION, Files.Profile.Achievements(), LogReport);
		}
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
		// A phone's player has the screen in hand before anything else.
		Controls.UseTouch();
#endif
		Files.Settings.SetChanged([this]() { FollowSettings(); });
		FollowLanguage();
	}

	FSdlApp::~FSdlApp() = default;

	std::optional<FError> FSdlApp::OpenWindow()
	{
		Window = SdlKit::FWindow::Create(Title);
		if (!Window)
		{
			return FError{std::string("the game's window cannot open: ") + SDL_GetError()};
		}
		Gpu = SdlKit::FWindowGpu::Create(Window->Get());
		if (!Gpu)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game's window cannot be drawn: %s", SDL_GetError());
			return FError{std::string(OptionsText::Stop::NoGraphics)};
		}
		SDL_GPUDevice* const Device = Gpu->Device();
		SDL_Log("Drawing through %s", SDL_GetGPUDeviceDriver(Device));
		Renderer = FFrameRenderer::Create(Device, Gpu->Format());
		if (!Renderer)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game cannot be drawn: %s", SDL_GetError());
			return FError{std::string(OptionsText::Stop::NoGraphics)};
		}
		TexturePacks = std::make_unique<FTextureModLibrary>(LogReport, FGpuDisplayDevice::MostBlockPixels(Device));
		Assets = std::make_unique<FPlayerAssets>(Files.Discs, Files.Settings, Files.Content, *TexturePacks, LogReport);
		DisplayDevice = std::make_unique<FGpuDisplayDevice>(Device, *TexturePacks);
		FolderChooser = std::make_unique<FDiscFolderChooser>(Window->Get(), Files.Discs, Files.Settings);
		FollowWindow();
		Window->Show();
		StartGame();
		LastCounter = SDL_GetPerformanceCounter();
		return std::nullopt;
	}

	void FSdlApp::FollowSettings()
	{
		const FPlayerSettings& Settings = Files.Settings.Settings();
		Controls.SetBindings(Files.Settings.PlayedControls());
		Files.Discs.FollowDiscFolder(Settings.DiscFolder);
		FollowWindow();
		if (Assets)
		{
			Assets->FollowSettings();
		}
		if (Host)
		{
			Host->Run().ApplySettings(Settings);
		}
	}

	void FSdlApp::FollowWindow()
	{
		// Once for each choice: the player may size the window otherwise after.
		const FDisplayOptions& Display = Files.Settings.Settings().Display;
		if (!bWindowFollowed || Display.bFullScreen != Followed.bFullScreen || Display.WindowSize != Followed.WindowSize)
		{
			Window->SetMode(Display.bFullScreen, {Display.WindowSize.Width, Display.WindowSize.Height});
		}
		Followed = Display;
		bWindowFollowed = true;
	}

	FDisplayModes FSdlApp::DisplayModes() const
	{
		FDisplayModes Modes;
#if !defined(SDL_PLATFORM_IOS) && !defined(SDL_PLATFORM_ANDROID)
		Modes.bSupportsFullscreen = true;
		for (const SdlKit::FWindow::FSize& Size : Window->DisplaySizes())
		{
			Modes.WindowSizes.push_back({Size.Width, Size.Height});
		}
		Modes.Window = {Window->Size().Width, Window->Size().Height};
#endif
		return Modes;
	}

	void FSdlApp::ShowGameIcon(const FIso9660& Disc)
	{
		const auto Index = FGameFileIndex::ReadFrom(Disc);
		const auto Icon = Index ? ReadGameIcon(Disc.Image(), *Index) : TResult<FGameIcon>(Index.Error());
		if (Icon)
		{
			Window->SetIcon({Icon->Pixels.front().data(), Icon->Pixels.size() * Icon->Pixels.front().size()}, FGameIcon::Size);
		}
	}

	void FSdlApp::ToggleFullScreen()
	{
		FPlayerSettings Settings = Files.Settings.Settings();
		Settings.Display.bFullScreen = !Settings.Display.bFullScreen;
		Files.Settings.Change(Settings);
	}

	void FSdlApp::FollowLanguage()
	{
		SetMenuLanguage(ShownMenuLanguage(Files.Settings.Settings().MenuLanguage, Files.Discs.Library().PlayedLanguage()));
	}

	void FSdlApp::StartGame()
	{
		SinceLooked = 0.0;
		FollowLanguage();
		const FIso9660* Disc = Files.Discs.StartDisc();
		if (Disc == nullptr)
		{
			return;
		}
		ShowGameIcon(*Disc);
		Files.OpenSaves();
		Files.Mods.GiveTo(Files.Discs.Library());
		Assets->GiveToDiscs();
		auto Powered = FGameHost::PowerOn(*Disc, Files.Discs.OtherDisc(), {Files.Content, Files.Mods.Folder()}, [this, Disc]() { return Sound.Start(*Disc); },
			Files.Settings.Settings(), *DisplayDevice);
		if (!Powered)
		{
			Stopped(Powered.Error(), false);
			return;
		}
		Host = std::move(*Powered);
		GiveGameServices();
	}

	void FSdlApp::GiveGameServices()
	{
		FGameServices Services;
		Services.Settings = &Files.Settings;
		Services.Discs = &Files.Discs;
		Services.Mods = &Files.Mods;
		Services.Saves = &*Files.Saves;
		Services.States = &*Files.States;
		Services.Glyphs = &Controls;
		Services.Keys = &Controls;
		Services.Assets = Assets.get();
		Services.DiscsLookedFor = [this]() { Assets->GiveToDiscs(); };
		Services.DiscFolder = FolderChooser.get();
		Services.Updates = &Updates;
		Services.Achievements = Achievements.get();
		Services.Typing = &TextTyping.Typing();
		Services.DisplayModes = [this]() { return DisplayModes(); };
		Services.Quit = [this]() { bQuit = true; };
		Services.Stopped = [this](const FError& Error) { Stopped(Error, true); };
		GiveServices(Host->Run(), std::move(Services));
	}

	void FSdlApp::Stopped(const FError& Error, bool bStarted)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game %s: %s", bStarted ? "stopped" : "cannot start", Error.Message.c_str());
		bAskForDiscs = false;
		const std::filesystem::path LogFile = PlaceOf(Files.Log.File());
		StopNotice = GameStoppedText(Error, bStarted, &LogFile, WELTALL_VERSION);
	}

	bool FSdlApp::TellStop()
	{
		const int Pressed = SdlKit::ShowMessage(Window ? Window->Get() : nullptr, Title, StopNotice, {std::string(OptionsText::Window::Exit)});
		StopNotice.clear();
		return Pressed >= 0;
	}

	void FSdlApp::Play(double DeltaSeconds)
	{
		const FDisplayOptions& Display = Files.Settings.Settings().Display;
		const bool bInUse = Window->HasFocus();
		const bool bHeld = !bInUse && Display.bPauseInBackground;
		// A game holding itself still makes no sound either, though it takes the player's buttons.
		Sound.Advance(DeltaSeconds, bHeld || Host->Run().HoldsGame(), !bInUse && !Display.bSoundInBackground);
		if (bHeld)
		{
			Input.RunMotors({});
			return;
		}
		FGameRun& Run = Host->Run();
		const FPlayedFrame Frame = Controls.TakeFrame(static_cast<float>(DeltaSeconds), !Run.UsesShouldersForSpeed(), Run.ReadsSecondPad());
		Run.AddViewInput(Frame.View);
		for (const EControlAction Key : Frame.PortKeys)
		{
			Run.PressPortKey(Key);
		}
		Run.SetPads(Frame.Pads);
		Run.Update(DeltaSeconds, Frame.Held);
		Input.RunMotors(Run.Motors());
	}

	void FSdlApp::AwaitDiscs(double DeltaSeconds)
	{
		SinceLooked += DeltaSeconds;
		if (FolderChooser->IsChoosing())
		{
			return;
		}
		if (bAskForDiscs)
		{
			AskForDiscs();
		}
		else if (SinceLooked >= LookAgainSeconds)
		{
			Files.Discs.Rescan();
			StartGame();
		}
	}

	void FSdlApp::AskForDiscs()
	{
		namespace Text = OptionsText::Discs;
		const bool bChooses = FolderChooser->CanChoose();
		std::vector<std::string> Buttons;
		if (bChooses)
		{
			Buttons.emplace_back(std::string(Text::ChooseFolderButton));
		}
		Buttons.emplace_back(std::string(Text::LookAgainButton));
		Buttons.emplace_back(std::string(OptionsText::Window::Exit));
		const int Pressed = SdlKit::ShowMessage(Window->Get(), Title, MissingText(Files, bChooses), Buttons);
		if (Pressed < 0)
		{
			bAskForDiscs = false;
			return;
		}
		if (Pressed == static_cast<int>(Buttons.size()) - 1)
		{
			bQuit = true;
			return;
		}
		if (bChooses && Pressed == 0)
		{
			FolderChooser->Choose();
			return;
		}
		Files.Discs.Rescan();
		StartGame();
	}

	SDL_AppResult FSdlApp::Iterate()
	{
		const uint64 Now = SDL_GetPerformanceCounter();
		const double DeltaSeconds = static_cast<double>(Now - LastCounter) / static_cast<double>(SDL_GetPerformanceFrequency());
		LastCounter = Now;
		Files.Settings.Advance(DeltaSeconds);
		FolderChooser->Follow();
		Assets->Tick();

		// A window beside others may leave the mouse free, which it then holds only while one of its buttons is held.
		const FDisplayOptions& Display = Files.Settings.Settings().Display;
		const bool bFree = !Display.bFullScreen && Display.WindowMouse == EWindowMouse::Free;
		Window->HoldMouse(Host && Window->HasFocus() && !FolderChooser->IsChoosing() && (!bFree || Input.IsMouseButtonHeld()));

		if (Host)
		{
			Play(DeltaSeconds);
			TextTyping.Follow(Window->Get());
		}
		if (!Draw())
		{
			Sound.Advance(0.0, true, true);
			Stopped(FError{std::string(OptionsText::Stop::GraphicsLost)}, true);
			TellStop();
			return SDL_APP_FAILURE;
		}
		if (!StopNotice.empty())
		{
			Window->HoldMouse(false);
			Sound.Advance(0.0, true, true);
			bQuit = TellStop() || bQuit;
		}
		else if (!Host && Files.Discs.StartDisc() == nullptr)
		{
			AwaitDiscs(DeltaSeconds);
		}
		else if (!Host && bAskForDiscs)
		{
			// Found in the folder the player just chose.
			bAskForDiscs = false;
			StartGame();
		}
		return bQuit ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
	}

	bool FSdlApp::Draw()
	{
		const bool bDrawn = Gpu->Draw([this](SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, int Width, int Height)
		{
			const FPlayerSettings& Settings = Files.Settings.Settings();
			Controls.FollowWindow(static_cast<float>(Width) / static_cast<float>(Height));
			const FTouchPad* Pad = Controls.ShownTouchPad();
			Renderer->Render(Commands, Target, Width, Height, Settings.Display, Host ? Host->Capture() : FDisplayFrame{},
				Pad != nullptr ? DrawTouchPad(*Pad, Height, Settings.Controls.TouchOpacity) : FTouchControlsDraw{});
		});
		if (!bDrawn)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The GPU takes no commands: %s", SDL_GetError());
		}
		return bDrawn;
	}

	SDL_AppResult FSdlApp::HandleEvent(const SDL_Event& Event)
	{
		switch (Event.type)
		{
		case SDL_EVENT_QUIT:
			return SDL_APP_SUCCESS;
		case SDL_EVENT_TERMINATING:
		case SDL_EVENT_WILL_ENTER_BACKGROUND:
			Files.Settings.SaveUnsaved();
			return SDL_APP_CONTINUE;
		case SDL_EVENT_KEY_DOWN:
			// Alt and Enter, or F11, as in the Unreal frontend.
			if (Event.key.scancode == SDL_SCANCODE_F11 || (Event.key.scancode == SDL_SCANCODE_RETURN && (Event.key.mod & SDL_KMOD_ALT) != 0))
			{
				if (!Event.key.repeat)
				{
					ToggleFullScreen();
				}
				return SDL_APP_CONTINUE;
			}
			break;
		default:
			break;
		}
		if (!TextTyping.HandleEvent(Event))
		{
			Input.HandleEvent(Event, Window->HoldsMouse());
		}
		return SDL_APP_CONTINUE;
	}
}
