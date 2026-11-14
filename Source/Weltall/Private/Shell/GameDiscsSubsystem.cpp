#include "Shell/GameDiscsSubsystem.h"

#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProperties.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Shell/FolderDialog.h"
#include "Shell/PlayerFolders.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "WeltallLog.h"

#include <array>

#if PLATFORM_ANDROID
#include <sys/stat.h>
#endif

namespace
{
	/** The menus' way to the computer's folder dialog: the subsystem's. */
	class FDiscFolderChooser final : public Weltall::IMenuDiscFolder
	{
	public:
		explicit FDiscFolderChooser(UGameDiscsSubsystem& InDiscs) : Discs(InDiscs) {}

		bool CanChoose() const override { return FolderDialog::IsAvailable(); }
		bool Choose() override { return Discs.ChooseFolder(); }
		bool IsChoosing() const override { return Discs.IsChoosingFolder(); }
		std::string Folder() const override { return std::string(TCHAR_TO_UTF8(*Discs.ChosenFolder())); }

	private:
		UGameDiscsSubsystem& Discs;
	};
}

FString UGameDiscsSubsystem::GamesFolder()
{
	FString Given;
	if (FParse::Value(FCommandLine::Get(), TEXT("-Games="), Given))
	{
		return FPaths::ConvertRelativePathToFull(Given);
	}
#if PLATFORM_ANDROID
	// Nothing lies beside an app the player can reach: its own folder on the shared storage, which a computer sees over
	// USB as Android/data/<package>/files.
	const FString Beside = FPlatformMisc::GamePersistentDownloadDir();
#elif PLATFORM_MAC
	// A downloaded app runs from a read-only place of the system's choosing, and nobody looks inside an app bundle: the
	// discs, and the Mods and Assets folders beside them, lie with the player's settings.
	const FString Beside = PlayerSettingsFolder();
#else
	// A packaged game's root holds its executable; the project's folder lies a level below it.
	const FString Beside = FPlatformProperties::RequiresCookedData() ? FPaths::RootDir() : FPaths::ProjectDir();
#endif
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(Beside, TEXT("Games")));
}

void UGameDiscsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if PLATFORM_ANDROID
	// The player copies the discs in from a computer, which finds the folder made for them (Android may refuse a
	// computer a new folder inside an app's own) and open to the shared storage's group, as the app's own folders are
	// not: adb's shell, in that group, is refused a file in them.
	const FString Games = GamesFolder();
	IFileManager::Get().MakeDirectory(*Games, true);
	chmod(TCHAR_TO_UTF8(*Games), S_IRWXU | S_IRWXG | S_ISGID);
#else
	UPlayerSettingsSubsystem* Settings = Collection.InitializeDependency<UPlayerSettingsSubsystem>();
	Chooser = MakeUnique<FDiscFolderChooser>(*this);
	// A disc folder chosen while the game runs is looked in at once.
	SettingsChanged = Settings->OnSettingsChanged.AddWeakLambda(this, [this]()
	{
		if (ChosenFolder() != Scanned)
		{
			Rescan();
		}
	});
#endif
#if PLATFORM_MAC
	// The player finds the folder made for the discs, and puts them in it.
	IFileManager::Get().MakeDirectory(*GamesFolder(), true);
#endif
	Scanned = ChosenFolder();
	Discs = ScanFolders();
	LogFound();
	LogNotes();
}

void UGameDiscsSubsystem::Deinitialize()
{
	if (UPlayerSettingsSubsystem* Settings = GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>())
	{
		Settings->OnSettingsChanged.Remove(SettingsChanged);
	}
	Chooser.Reset();
	Super::Deinitialize();
}

FString UGameDiscsSubsystem::ChosenFolder() const
{
#if PLATFORM_ANDROID
	return {};
#else
	const std::filesystem::path Folder = Weltall::ChosenDiscFolder(GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>()->Settings().DiscFolder);
	if (Folder.empty())
	{
		return {};
	}
	const std::u8string Name = Folder.u8string();
	return FPaths::ConvertRelativePathToFull(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Name.c_str())));
#endif
}

bool UGameDiscsSubsystem::ChooseFolder()
{
	if (bChoosing || !Chooser || !FolderDialog::IsAvailable())
	{
		return false;
	}
	bChoosing = true;
	OnChoosingChanged.Broadcast();
	const FString Shown = ChosenFolder().IsEmpty() ? GamesFolder() : ChosenFolder();
	FolderDialog::Open(TEXT("Choose the folder with your Xenogears disc images"), Shown, [Weak = TWeakObjectPtr<UGameDiscsSubsystem>(this)](const FString& Folder)
	{
		if (UGameDiscsSubsystem* Discs = Weak.Get())
		{
			Discs->FolderChosen(Folder);
		}
	});
	return true;
}

void UGameDiscsSubsystem::FolderChosen(const FString& Folder)
{
	bChoosing = false;
	OnChoosingChanged.Broadcast();
	if (Folder.IsEmpty() || !Chooser)
	{
		return;
	}
	UE_LOG(LogWeltall, Log, TEXT("Disc folder chosen: %s"), *Folder);
	GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>()->KeepDiscFolder(std::string(TCHAR_TO_UTF8(*Folder)));
}

Weltall::FGameLibrary UGameDiscsSubsystem::ScanFolders() const
{
	if (Scanned.IsEmpty())
	{
		return Weltall::FGameLibrary::Scan(std::filesystem::path(*GamesFolder()));
	}
	const std::array<std::filesystem::path, 2> Folders{std::filesystem::path(*GamesFolder()), std::filesystem::path(*Scanned)};
	return Weltall::FGameLibrary::Scan(Folders);
}

void UGameDiscsSubsystem::LogFound() const
{
	const int32 Count = static_cast<int32>(Discs.Releases().size());
	if (Scanned.IsEmpty())
	{
		UE_LOG(LogWeltall, Log, TEXT("Found %d of the game's discs in %s"), Count, *GamesFolder());
	}
	else
	{
		UE_LOG(LogWeltall, Log, TEXT("Found %d of the game's discs in %s and %s"), Count, *GamesFolder(), *Scanned);
	}
}

const Weltall::FIso9660* UGameDiscsSubsystem::Find(Weltall::EDiscRelease Release) const
{
	return Discs.Find(Release);
}

void UGameDiscsSubsystem::Rescan()
{
	const std::size_t Before = Discs.Releases().size();
	const bool bNewFolder = ChosenFolder() != Scanned;
	Scanned = ChosenFolder();
	Discs.Adopt(ScanFolders());
	if (Discs.Releases().size() != Before || bNewFolder)
	{
		LogFound();
		LogNotes();
	}
}

void UGameDiscsSubsystem::LogNotes() const
{
	for (const Weltall::FLibraryNote& Note : Discs.Notes())
	{
		const std::u8string File = std::filesystem::path(Note.File).make_preferred().u8string();
		UE_LOG(LogWeltall, Warning, TEXT("%s: %hs"), UTF8_TO_TCHAR(reinterpret_cast<const char*>(File.c_str())), Note.Text.c_str());
	}
}
