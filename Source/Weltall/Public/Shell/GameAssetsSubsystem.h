#pragma once

#include "CoreMinimal.h"
#include "Host/PlayerAssets.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"

#include <optional>

#include "GameAssetsSubsystem.generated.h"

/** The player's exports and replacements (Weltall::FPlayerAssets), which go on with the export that runs at each frame. */
UCLASS()
class WELTALL_API UGameAssetsSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	Weltall::FPlayerAssets& Assets() { return *Held; }

	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override;
	virtual bool IsTickable() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;
	virtual TStatId GetStatId() const override;

private:
	std::optional<Weltall::FPlayerAssets> Held;
	FDelegateHandle SettingsChanged;
};
