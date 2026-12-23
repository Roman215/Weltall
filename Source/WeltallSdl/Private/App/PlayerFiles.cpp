#include "App/PlayerFiles.h"

#include "Kit/ProgramFolders.h"

#include <SDL3/SDL_platform_defines.h>

namespace Weltall::Sdl
{
	namespace
	{
		FPlayerProfile FindProfile()
		{
			const std::filesystem::path Program = SdlKit::ProgramFolder();
#if defined(SDL_PLATFORM_IOS)
			// Where the player reaches their saves and the log through the Files app.
			return {Program / "Settings", Program / "Saves"};
#else
			return ProfileOfProgram(Program, UserProfile(SdlKit::UserFolder()), LogReport);
#endif
		}
	}

	FPlayerFiles::FPlayerFiles(const std::filesystem::path& Games)
		: Profile(FindProfile()),
		Log(Profile.Settings / "Logs"),
		Content(SdlKit::ContentFolder()),
		Settings(Profile.SettingsFile(), LogReport),
		Discs(Games, SdlKit::ProgramFolder(), Settings.Settings().DiscFolder, LogReport, Settings.Settings().GameLanguage),
		Mods(Games, Settings.Settings(), LogReport)
	{
	}

	void FPlayerFiles::OpenSaves()
	{
		const EDiscEdition Edition = Discs.Library().PlayedEdition();
		Saves.emplace(EditionFolder(Profile.Saves, Edition));
		States.emplace(EditionFolder(Profile.States(), Edition));
	}
}
