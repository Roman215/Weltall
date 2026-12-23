#include "Shell/GameDiscsSubsystem.h"

#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformProperties.h"
#include "Menu/OptionsText.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Shell/FolderDialog.h"
#include "Shell/PlayerFolders.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "WeltallLog.h"

#include <filesystem>
#include <string>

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
		std::string Folder() const override
		{
			const std::filesystem::path Chosen = Discs.Discs().Chosen();
			return Chosen.empty() ? std::string() : std::string(TCHAR_TO_UTF8(*EnginePath(Chosen)));
		}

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
#else
	// A packaged game's root holds its executable; the project's folder lies a level below it.
	const FString Beside = FPlatformProperties::RequiresCookedData() ? FPaths::RootDir() : FPaths::ProjectDir();
#endif
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(Beside, TEXT("Games")));
}

void UGameDiscsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UPlayerSettingsSubsystem* Settings = Collection.InitializeDependency<UPlayerSettingsSubsystem>();
	const std::filesystem::path Games(*GamesFolder());
	const std::filesystem::path Program(*FPaths::ConvertRelativePathToFull(FPlatformProcess::BaseDir()));
#if PLATFORM_ANDROID
	// The player copies the discs in from a computer, which finds the folder made for them (Android may refuse a
	// computer a new folder inside an app's own) and open to the shared storage's group, as the app's own folders are
	// not: adb's shell, in that group, is refused a file in them.
	IFileManager::Get().MakeDirectory(*GamesFolder(), true);
	chmod(Games.c_str(), S_IRWXU | S_IRWXG | S_ISGID);
	Found.emplace(Games, Program, std::string(), LogReport, Settings->Settings().GameLanguage);
#else
	Chooser = MakeUnique<FDiscFolderChooser>(*this);
	// A disc folder chosen while the game runs is looked in at once.
	SettingsChanged = Settings->OnSettingsChanged.AddWeakLambda(this, [this, Settings]() { Found->FollowDiscFolder(Settings->Settings().DiscFolder); });
	Found.emplace(Games, Program, Settings->Settings().DiscFolder, LogReport, Settings->Settings().GameLanguage);
#endif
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

bool UGameDiscsSubsystem::ChooseFolder()
{
	if (bChoosing || !Chooser || !FolderDialog::IsAvailable())
	{
		return false;
	}
	bChoosing = true;
	OnChoosingChanged.Broadcast();
	const std::filesystem::path Chosen = Found->Chosen();
	const FString Shown = Chosen.empty() ? GamesFolder() : EnginePath(Chosen);
	const std::string Title(Weltall::OptionsText::Window::ChooseDiscFolder);
	FolderDialog::Open(UTF8_TO_TCHAR(Title.c_str()), Shown, [Weak = TWeakObjectPtr<UGameDiscsSubsystem>(this)](const FString& Folder)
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
	GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>()->Keeper().KeepDiscFolder(std::string(TCHAR_TO_UTF8(*Folder)));
}
