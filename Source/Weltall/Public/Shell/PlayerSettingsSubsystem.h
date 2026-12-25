#pragma once

#include "CoreMinimal.h"
#include "Host/SettingsKeeper.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"

#include <memory>

#include "PlayerSettingsSubsystem.generated.h"

/**
 * The player's settings (Weltall::FSettingsKeeper), kept in the platform's standard folder for a user's settings: what is
 * not written yet is as the app goes into the background and as the game ends.
 */
UCLASS()
class WELTALL_API UPlayerSettingsSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	DECLARE_MULTICAST_DELEGATE(FOnSettingsChanged);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const Weltall::FPlayerSettings& Settings() const { return Kept->Settings(); }
	/** The player's controls as the game played reads them. */
	const Weltall::FControlBindings& PlayedControls() const { return Kept->PlayedControls(); }
	/** What changes the settings and writes them. */
	Weltall::FSettingsKeeper& Keeper() { return *Kept; }

	/** Told after every change the player makes to the settings. */
	FOnSettingsChanged OnSettingsChanged;

	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override;
	virtual bool IsTickable() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;
	virtual TStatId GetStatId() const override;

private:
	void SaveUnsaved();

	std::unique_ptr<Weltall::FSettingsKeeper> Kept;
	FDelegateHandle BackgroundHandle;
};
