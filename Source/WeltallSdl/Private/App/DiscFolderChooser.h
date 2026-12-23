#pragma once

#include "Kit/Dialogs.h"
#include "Menu/MenuDiscFolder.h"

#include <string>

struct SDL_Window;

namespace Weltall
{
	class FGameDiscs;
	class FSettingsKeeper;
}

namespace Weltall::Sdl
{
	/** The desktop's folder dialog over the game's window, whose choice becomes the settings' disc folder. */
	class FDiscFolderChooser final : public IMenuDiscFolder
	{
	public:
		/** What it is given must outlive it. */
		FDiscFolderChooser(SDL_Window* InWindow, const FGameDiscs& InDiscs, FSettingsKeeper& InSettings);

		bool CanChoose() const override;
		bool Choose() override;
		bool IsChoosing() const override;
		std::string Folder() const override;

		/** Keeps the folder the player chose since the last call. */
		void Follow();

	private:
		SDL_Window* Window;
		const FGameDiscs& Discs;
		FSettingsKeeper& Settings;
		SdlKit::FFolderDialog Dialog;
	};
}
