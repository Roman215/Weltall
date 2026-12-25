#pragma once

#include "Achievements/Achievements.h"
#include "App/DiscFolderChooser.h"
#include "App/PlayerFiles.h"
#include "App/SystemWebPages.h"
#include "Audio/GameSoundOutput.h"
#include "Host/PlayerControls.h"
#include "Host/UpdateCheck.h"
#include "Input/DeviceInput.h"
#include "Input/TextTyping.h"
#include "Kit/Window.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace SdlKit
{
	class FWindowGpu;
}

namespace Weltall
{
	class FPlayerAssets;
	class FTextureModLibrary;
	struct FDisplayModes;
	struct FError;
}

namespace Weltall::Sdl
{
	class FFrameRenderer;
	class FGameHost;
	class FGpuDisplayDevice;

	/**
	 * The game in a window, played with the player's own files and devices: powered on from the discs found in the Games
	 * folder beside the program (or the folder -Games= names) and the folder the player chose, which they are asked for while there
	 * is none, and shown at the display's rate.
	 */
	class FSdlApp
	{
	public:
		/** Null when the window or the GPU cannot be had, which the player is told. */
		static std::unique_ptr<FSdlApp> Start(int ArgumentCount, char** Arguments);

		~FSdlApp();

		SDL_AppResult Iterate();
		SDL_AppResult HandleEvent(const SDL_Event& Event);

	private:
		explicit FSdlApp(const std::filesystem::path& Games);

		/** The window and what draws in it; what the player is told when they cannot be had. */
		std::optional<FError> OpenWindow();
		/** The settings as they are now taken by everything that follows them. */
		void FollowSettings();
		void FollowWindow();
		/** The modes a window can have on its display, for the options screen. */
		FDisplayModes DisplayModes() const;
		/** The game's own picture, from its disc, as the window's icon. */
		void ShowGameIcon(const FIso9660& Disc);
		/** The other of the window and the whole display, kept in the settings. */
		void ToggleFullScreen();

		/** The game powered on from the discs found; nothing where there are none. */
		void StartGame();
		/** The port's words, the notices' too, in the player's menu language. */
		void FollowLanguage();
		/** What the game runs with besides its discs. */
		void GiveGameServices();
		/** The game played for a display frame, or held still while the player has another window in use. */
		void Play(double DeltaSeconds);
		/** No disc was found yet: looked for again, the player told where they go. */
		void AwaitDiscs(double DeltaSeconds);
		void AskForDiscs();
		/** The game cannot go on, or start: the player is told after the next picture. */
		void Stopped(const FError& Error, bool bStarted);
		/** Tells them; whether they answered. */
		bool TellStop();
		/** False when the GPU takes no more. */
		bool Draw();

		FPlayerFiles Files;
		FSystemWebPages Web;
		FUpdateCheck Updates;
		/** None in a run nobody attends: it would play for the player's account. */
		std::unique_ptr<FAchievements> Achievements;
		FTextTyping TextTyping;
		FPlayerControls Controls;
		FDeviceInput Input;
		std::unique_ptr<SdlKit::FWindow> Window;
		std::unique_ptr<SdlKit::FWindowGpu> Gpu;
		std::unique_ptr<FDiscFolderChooser> FolderChooser;
		std::unique_ptr<FFrameRenderer> Renderer;
		/** The texture packs' pictures, for what the GPU can hold, and the player's other assets with them. */
		std::unique_ptr<FTextureModLibrary> TexturePacks;
		std::unique_ptr<FPlayerAssets> Assets;
		/** What the game's display keeps on the GPU: it goes after the game. */
		std::unique_ptr<FGpuDisplayDevice> DisplayDevice;
		/** The sound goes after the game that plays it. */
		FGameSoundOutput Sound;
		std::unique_ptr<FGameHost> Host;

		/** The window's mode as the settings last had it. */
		FDisplayOptions Followed;
		bool bWindowFollowed = false;
		uint64 LastCounter = 0;
		/** Real time since the discs were last looked for. */
		double SinceLooked = 0.0;
		/** The player is to be told that there are no discs: at the start, and each time their answer found none. */
		bool bAskForDiscs = true;
		/** What the player is told of the game's stop, once the last picture is shown. */
		std::string StopNotice;
		bool bQuit = false;
	};
}
