#include "Shell/GameAssetsSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Rendering/TextureMods.h"
#include "Shell/DeviceFilesSubsystem.h"
#include "Shell/GameDiscsSubsystem.h"
#include "Shell/PackagedContent.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "WeltallLog.h"

void UGameAssetsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UGameDiscsSubsystem>();
	Collection.InitializeDependency<UPlayerSettingsSubsystem>();
	// Opens the packs the player keeps outside the game's folders.
	Collection.InitializeDependency<UDeviceFilesSubsystem>();
	UPlayerSettingsSubsystem* const Settings = GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>();
	Held.emplace(GetGameInstance()->GetSubsystem<UGameDiscsSubsystem>()->Discs(), Settings->Keeper(), PackagedContent(), TextureMods(), LogReport);
	SettingsChanged = Settings->OnSettingsChanged.AddWeakLambda(this, [this]() { Held->FollowSettings(); });
}

void UGameAssetsSubsystem::Deinitialize()
{
	GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>()->OnSettingsChanged.Remove(SettingsChanged);
	Held.reset();
	Super::Deinitialize();
}

void UGameAssetsSubsystem::Tick(float)
{
	Held->Tick();
}

ETickableTickType UGameAssetsSubsystem::GetTickableTickType() const
{
	return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
}

bool UGameAssetsSubsystem::IsTickable() const
{
	return Held && Held->IsExporting();
}

UWorld* UGameAssetsSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance()->GetWorld();
}

TStatId UGameAssetsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGameAssetsSubsystem, STATGROUP_Tickables);
}
