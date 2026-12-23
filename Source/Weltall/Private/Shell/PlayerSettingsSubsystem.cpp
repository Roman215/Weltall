#include "Shell/PlayerSettingsSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CoreDelegates.h"
#include "Shell/GraphicsStart.h"
#include "Shell/PlayerFolders.h"
#include "WeltallLog.h"

void UPlayerSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Kept = std::make_unique<Weltall::FSettingsKeeper>(PlayerProfile().SettingsFile(), LogReport);
	Kept->SetChanged([this]() { OnSettingsChanged.Broadcast(); });
	if (GraphicsStart::HasLeftDirectX12())
	{
		Kept->KeepGraphics(Weltall::EGraphicsApi::DirectX11);
		GraphicsStart::KeptWithSettings();
	}
	// A phone's system may end the app at any moment once it is in the background, with no word to it.
	BackgroundHandle = FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddUObject(this, &UPlayerSettingsSubsystem::SaveUnsaved);
}

void UPlayerSettingsSubsystem::Deinitialize()
{
	FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(BackgroundHandle);
	SaveUnsaved();
	Super::Deinitialize();
}

void UPlayerSettingsSubsystem::SaveUnsaved()
{
	Kept->SaveUnsaved();
}

void UPlayerSettingsSubsystem::Tick(float DeltaTime)
{
	Kept->Advance(DeltaTime);
}

ETickableTickType UPlayerSettingsSubsystem::GetTickableTickType() const
{
	return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
}

bool UPlayerSettingsSubsystem::IsTickable() const
{
	return Kept && Kept->HasUnsaved();
}

UWorld* UPlayerSettingsSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance()->GetWorld();
}

TStatId UPlayerSettingsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPlayerSettingsSubsystem, STATGROUP_Tickables);
}
