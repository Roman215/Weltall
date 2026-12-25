#include "Shell/AchievementsSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Input/ScreenKeyboard.h"
#include "Misc/App.h"
#include "Shell/EngineWebPages.h"
#include "Shell/GameVersion.h"
#include "Shell/PlayerFolders.h"
#include "WeltallLog.h"

#include <string>

void UAchievementsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!FApp::IsUnattended())
	{
		Web = MakeUnique<FEngineWebPages>();
		Followed = MakeUnique<Weltall::FAchievements>(*Web, std::string(TCHAR_TO_UTF8(*ProjectVersion())), PlayerProfile().Achievements(), LogReport);
	}
#if PLATFORM_ANDROID
	Keyboard = MakeShared<FScreenKeyboard>(Typed);
#endif
}

void UAchievementsSubsystem::Deinitialize()
{
	Keyboard.Reset();
	Followed.Reset();
	Web.Reset();
	Super::Deinitialize();
}

void UAchievementsSubsystem::TypeLetter(TCHAR Letter)
{
	if (Letter == TEXT('\b'))
	{
		Typed.Erase();
		return;
	}
	const FTCHARToUTF8 Bytes(&Letter, 1);
	Typed.Add(std::string_view(reinterpret_cast<const char*>(Bytes.Get()), static_cast<std::size_t>(Bytes.Length())));
}

void UAchievementsSubsystem::Paste()
{
	FString Copied;
	FPlatformApplicationMisc::ClipboardPaste(Copied);
	Typed.Add(std::string(TCHAR_TO_UTF8(*Copied)));
}

void UAchievementsSubsystem::Tick(float DeltaTime)
{
	Keyboard->Follow(DeltaTime);
}

ETickableTickType UAchievementsSubsystem::GetTickableTickType() const
{
	return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
}

UWorld* UAchievementsSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance()->GetWorld();
}

TStatId UAchievementsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAchievementsSubsystem, STATGROUP_Tickables);
}
