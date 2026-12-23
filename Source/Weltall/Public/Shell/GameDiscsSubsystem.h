#pragma once

#include "CoreMinimal.h"
#include "Host/GameDiscs.h"
#include "Menu/MenuDiscFolder.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include <optional>

#include "GameDiscsSubsystem.generated.h"

/** The player's discs (Weltall::FGameDiscs), and the computer's folder dialog that chooses the folder besides Games. */
UCLASS()
class WELTALL_API UGameDiscsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** The folder the discs are looked for in, and its subfolders: Games beside the game, or the one given as -Games=. */
	static FString GamesFolder();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	Weltall::FGameDiscs& Discs() { return *Found; }
	/** What was found, and the notes on the rest. */
	const Weltall::FGameLibrary& Library() const { return Found->Library(); }

	/** The computer's folder dialog that chooses the disc folder, for the menus; null where there is no disc folder. */
	Weltall::IMenuDiscFolder* FolderChooser() { return Chooser.Get(); }

	/** Opens the computer's folder dialog, the folder chosen kept as the disc folder; false where none opens, or one is open. */
	bool ChooseFolder();
	bool IsChoosingFolder() const { return bChoosing; }

	/** Told as the folder dialog opens and as it closes. */
	FSimpleMulticastDelegate OnChoosingChanged;

private:
	void FolderChosen(const FString& Folder);

	std::optional<Weltall::FGameDiscs> Found;
	TUniquePtr<Weltall::IMenuDiscFolder> Chooser;
	bool bChoosing = false;
	FDelegateHandle SettingsChanged;
};
