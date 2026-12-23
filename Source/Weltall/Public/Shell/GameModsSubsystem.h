#pragma once

#include "CoreMinimal.h"
#include "Host/PlayerMods.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include <optional>

#include "GameModsSubsystem.generated.h"

/** The player's mods (Weltall::FPlayerMods), found and given to the discs as the game starts. */
UCLASS()
class WELTALL_API UGameModsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static FString ModsFolder();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	Weltall::FPlayerMods& Mods() { return *Found; }

private:
	std::optional<Weltall::FPlayerMods> Found;
};
