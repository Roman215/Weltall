#include "Shell/GameModsSubsystem.h"

#include "Engine/GameInstance.h"
#include "Mods/DeviceMods.h"
#include "Shell/DeviceFilesSubsystem.h"
#include "Shell/GameDiscsSubsystem.h"
#include "Shell/PlayerFolders.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "WeltallLog.h"

FString UGameModsSubsystem::ModsFolder()
{
	return EnginePath(Weltall::ModsFolderBeside(std::filesystem::path(*UGameDiscsSubsystem::GamesFolder())));
}

void UGameModsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UGameDiscsSubsystem* Discs = Collection.InitializeDependency<UGameDiscsSubsystem>();
	const UPlayerSettingsSubsystem* Settings = Collection.InitializeDependency<UPlayerSettingsSubsystem>();
	if (UDeviceFilesSubsystem::UsesPicker())
	{
		// A release added or removed while the game read the one in use takes effect now, before mods are looked for.
		Weltall::FinishModChanges(UDeviceFilesSubsystem::PlayerFoldersRoot());
	}
	Found.emplace(std::filesystem::path(*UGameDiscsSubsystem::GamesFolder()), Settings->Settings(), LogReport);
	Found->GiveTo(Discs->Library());
}
