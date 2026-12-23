#include "Shell/SaveStoreSubsystem.h"

#include "Shell/PlayerFolders.h"

void USaveStoreSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Open(Weltall::EDiscEdition::Usa);
}

void USaveStoreSubsystem::Open(Weltall::EDiscEdition Edition)
{
	Saves.emplace(Weltall::EditionFolder(PlayerProfile().Saves, Edition));
	StateSlots.emplace(Weltall::EditionFolder(PlayerProfile().States(), Edition));
}
