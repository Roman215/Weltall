#include "Shell/PlayerFolders.h"

#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformProperties.h"
#include "Misc/Paths.h"
#include "WeltallLog.h"

namespace
{
	Weltall::FPlayerProfile FindProfile()
	{
#if PLATFORM_ANDROID
		const std::filesystem::path Folder(FPlatformMisc::GamePersistentDownloadDir());
		return {Folder / "Settings", Folder / "Saves"};
#else
#if PLATFORM_WINDOWS
		const Weltall::FPlayerProfile User = Weltall::UserProfile(std::filesystem::path(FPlatformProcess::UserSettingsDir()));
#else
		const Weltall::FPlayerProfile User = Weltall::UserProfile(std::filesystem::path(FPlatformProcess::UserHomeDir()));
#endif
#if PLATFORM_WINDOWS || PLATFORM_LINUX
		if (FPlatformProperties::RequiresCookedData())
		{
			return Weltall::ProfileOfProgram(std::filesystem::path(*FPaths::ConvertRelativePathToFull(FPaths::RootDir())), User, LogReport);
		}
#endif
		return User;
#endif
	}
}

const Weltall::FPlayerProfile& PlayerProfile()
{
	static const Weltall::FPlayerProfile Profile = FindProfile();
	return Profile;
}

FString EnginePath(const std::filesystem::path& Path)
{
	return FPaths::ConvertRelativePathToFull(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Path.generic_u8string().c_str())));
}
