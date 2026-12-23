#include "App/DiscFolderChooser.h"

#include "Foundation/PathText.h"
#include "Host/GameDiscs.h"
#include "Host/SettingsKeeper.h"

#include <SDL3/SDL_log.h>

namespace Weltall::Sdl
{
	FDiscFolderChooser::FDiscFolderChooser(SDL_Window* InWindow, const FGameDiscs& InDiscs, FSettingsKeeper& InSettings)
		: Window(InWindow), Discs(InDiscs), Settings(InSettings)
	{
	}

	bool FDiscFolderChooser::CanChoose() const
	{
		return SdlKit::FFolderDialog::IsAvailable();
	}

	bool FDiscFolderChooser::Choose()
	{
		return CanChoose() && Dialog.Open(Window, PathText(Discs.Chosen().empty() ? Discs.Games() : Discs.Chosen()));
	}

	bool FDiscFolderChooser::IsChoosing() const
	{
		return Dialog.IsOpen();
	}

	std::string FDiscFolderChooser::Folder() const
	{
		return PathText(Discs.Chosen());
	}

	void FDiscFolderChooser::Follow()
	{
		if (const std::optional<std::string> Chosen = Dialog.TakeChosen())
		{
			SDL_Log("Disc folder chosen: %s", Chosen->c_str());
			Settings.KeepDiscFolder(*Chosen);
		}
	}
}
