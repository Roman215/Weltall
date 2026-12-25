#include "Shell/UpdatesSubsystem.h"

#include "Misc/App.h"
#include "Shell/EngineWebPages.h"
#include "Shell/GameVersion.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "WeltallLog.h"

void UUpdatesSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UPlayerSettingsSubsystem* Settings = Collection.InitializeDependency<UPlayerSettingsSubsystem>();
	Web = MakeUnique<FEngineWebPages>();
	Check = MakeUnique<Weltall::FUpdateCheck>(*Web, std::string(TCHAR_TO_UTF8(*ProjectVersion())),
		[](const std::string& Line) { UE_LOG(LogWeltall, Log, TEXT("%hs"), Line.c_str()); });
	if (Settings->Settings().bCheckForUpdates && !FApp::IsUnattended())
	{
		Check->Check();
	}
}

void UUpdatesSubsystem::Deinitialize()
{
	Check.Reset();
	Web.Reset();
	Super::Deinitialize();
}

Weltall::IMenuUpdates* UUpdatesSubsystem::Updates()
{
	return Check.Get();
}
