#pragma once

#include "CoreMinimal.h"
#include "Media/GameLibrary.h"
#include "Menu/MenuDiscFolder.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "GameDiscsSubsystem.generated.h"

/**
 * The player's discs, found in the Games folder beside the game when it starts, and on a computer in the folder the
 * player chose besides it (the settings' disc folder), where they lie.
 */
UCLASS()
class WELTALL_API UGameDiscsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** The folder the discs are looked for in, and its subfolders: Games beside the game, or the one given as -Games=. */
	static FString GamesFolder();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The disc folder the player chose, looked in after Games; empty when there is none (and on a device with a picker). */
	FString ChosenFolder() const;

	/** The disc of a release, or null when the folders have none. */
	const Weltall::FIso9660* Find(Weltall::EDiscRelease Release) const;

	/** Looks in the folders again: discs not found before are added, the ones found stay (the game may be reading them). */
	void Rescan();

	/** What was found, and the notes on the rest. */
	const Weltall::FGameLibrary& Library() const { return Discs; }

	/** The computer's folder dialog that chooses the disc folder, for the menus; null where there is no disc folder. */
	Weltall::IMenuDiscFolder* FolderChooser() { return Chooser.Get(); }

	/** Opens the computer's folder dialog, the folder chosen kept as the disc folder; false where none opens, or one is open. */
	bool ChooseFolder();
	bool IsChoosingFolder() const { return bChoosing; }

	/** Told as the folder dialog opens and as it closes. */
	FSimpleMulticastDelegate OnChoosingChanged;

private:
	void FolderChosen(const FString& Folder);

	/** Games and the chosen folder, the discs of the first played before copies alike in the second. */
	Weltall::FGameLibrary ScanFolders() const;
	void LogFound() const;
	void LogNotes() const;

	Weltall::FGameLibrary Discs;
	/** The chosen folder as last looked in. */
	FString Scanned;
	TUniquePtr<Weltall::IMenuDiscFolder> Chooser;
	bool bChoosing = false;
	FDelegateHandle SettingsChanged;
};
