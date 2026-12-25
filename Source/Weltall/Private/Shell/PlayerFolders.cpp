#include "Shell/PlayerFolders.h"

#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformProperties.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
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
		// The engine's own switch for another user folder.
		FString Given;
		if (FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Given))
		{
			const std::filesystem::path Folder(*FPaths::ConvertRelativePathToFull(Given));
			return {Folder, Folder / "Saves"};
		}
#if PLATFORM_WINDOWS
		const std::filesystem::path Base(FPlatformProcess::UserSettingsDir());
#else
		const std::filesystem::path Base(FPlatformProcess::UserHomeDir());
#endif
#if PLATFORM_WINDOWS || PLATFORM_LINUX
		if (FPlatformProperties::RequiresCookedData())
		{
			return Weltall::ProfileOfProgram(std::filesystem::path(*FPaths::ConvertRelativePathToFull(FPaths::RootDir())), Base, LogReport);
		}
#endif
		return Weltall::UserProfile(Base);
#endif
	}

#if PLATFORM_WINDOWS || PLATFORM_LINUX
	/** Finds, and moves, the profile before the engine opens its log there; the engine's own files go into a portable one. */
	void FindBeforeTheLog()
	{
		if (!FPlatformProperties::RequiresCookedData())
		{
			return;
		}
		const Weltall::FPlayerProfile& Profile = PlayerProfile();
		if (Profile.bPortable)
		{
			FCommandLine::Append(*FString::Printf(TEXT(" -UserDir=\"%s\""), *EnginePath(Profile.Settings)));
		}
	}

	// The engine settles its folders for good as it looks for pak files, right after this delegate.
	FDelayedAutoRegisterHelper HookBeforeTheLog(EDelayedRegisterRunPhase::StartOfEnginePreInit, []
	{
		FCoreDelegates::OnOutputDevicesInit.AddStatic(&FindBeforeTheLog);
	});
#endif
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
