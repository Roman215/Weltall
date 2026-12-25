#include "Shell/WeltallGameMode.h"

#include "Audio/GameSoundSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Foundation/Result.h"
#include "GenericPlatform/GenericPlatformOutputDevices.h"
#include "Framework/Application/SlateApplication.h"
#include "Host/GameServices.h"
#include "Host/HostNotices.h"
#include "Input/ButtonGlyphSubsystem.h"
#include "Input/KeyListenerSubsystem.h"
#include "Input/WeltallPlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Menu/MenuLanguage.h"
#include "Menu/OptionsText.h"
#include "Misc/Paths.h"
#include "Screens/GameLoopScreen.h"
#include "Screens/GameScreenSubsystem.h"
#include "Shell/AchievementsSubsystem.h"
#include "Shell/DeviceFilesSubsystem.h"
#include "Shell/FolderDialog.h"
#include "Shell/GameDiscsSubsystem.h"
#include "Shell/GameModsSubsystem.h"
#include "Shell/GameAssetsSubsystem.h"
#include "Shell/GameNotice.h"
#include "Shell/GameVersion.h"
#include "Shell/GameWindowSubsystem.h"
#include "Shell/PlayerFolders.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "Shell/SaveStoreSubsystem.h"
#include "Shell/UpdatesSubsystem.h"
#include "TimerManager.h"
#include "WeltallLog.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

#include <filesystem>
#include <string>

namespace
{
	FText TextOf(const std::string& Message)
	{
		return FText::FromString(FString(UTF8_TO_TCHAR(Message.c_str())));
	}

	std::filesystem::path LogFile()
	{
		return std::filesystem::path(*FPaths::ConvertRelativePathToFull(FGenericPlatformOutputDevices::GetAbsoluteLogFilename()));
	}
}

AWeltallGameMode::AWeltallGameMode()
{
	PlayerControllerClass = AWeltallPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}

bool AWeltallGameMode::PlayerCanRestart_Implementation(APlayerController*)
{
	return false;
}

void AWeltallGameMode::BeginPlay()
{
	Super::BeginPlay();
	// Nothing in the world moves by physics: its scene is never stepped.
	GetWorld()->bShouldSimulatePhysics = false;
	ChoosingChanged = GetGameInstance()->GetSubsystem<UGameDiscsSubsystem>()->OnChoosingChanged.AddUObject(this, &AWeltallGameMode::FollowInput);
	FollowInput();
	if (StartGame())
	{
		return;
	}
	UE_LOG(LogWeltall, Error, TEXT("No disc of the game is in %s"), *UGameDiscsSubsystem::GamesFolder());
	AwaitDiscs();
}

void AWeltallGameMode::AwaitDiscs()
{
	if (UDeviceFilesSubsystem::UsesPicker())
	{
		ShowDiscsPicked(false);
	}
	else
	{
		TArray<FNoticeButton> Buttons;
		if (FolderDialog::IsAvailable())
		{
			UGameDiscsSubsystem* Discs = GetGameInstance()->GetSubsystem<UGameDiscsSubsystem>();
			Buttons.Add({TextOf(std::string(Weltall::OptionsText::Discs::ChooseFolderButton)), [Discs]() { Discs->ChooseFolder(); }});
		}
		ShowNotice(DiscsMissing(), false, MoveTemp(Buttons));
	}
	GetWorldTimerManager().SetTimer(LookAgain, this, &AWeltallGameMode::LookForDiscs, 2.0f, true);
}

void AWeltallGameMode::ShowDiscsPicked(bool bContinue)
{
	namespace Text = Weltall::OptionsText::Discs;
	UDeviceFilesSubsystem* Picker = GetGameInstance()->GetSubsystem<UDeviceFilesSubsystem>();
	TArray<FNoticeButton> Buttons;
	Buttons.Add({TextOf(std::string(Text::AddFolderButton)), [Picker]() { Picker->Start(Weltall::EDeviceTransfer::DiscFolder); }});
	Buttons.Add({TextOf(std::string(Text::AddButton)), [Picker]() { Picker->Start(Weltall::EDeviceTransfer::Discs); }});
	if (bContinue)
	{
		// The notice goes with the button: after its click.
		Buttons.Add({TextOf(std::string(Text::ContinueButton)), [this]() { GetWorldTimerManager().SetTimerForNextTick(this, &AWeltallGameMode::ContinueWithOneDisc); }});
	}
	bContinueOffered = bContinue;
	ShowNotice(TextOf(std::string(Text::MissingPicked)), false, MoveTemp(Buttons), [this]() { return DiscsAdded(); });
}

void AWeltallGameMode::LookForDiscs()
{
	Weltall::FGameDiscs& Discs = GetGameInstance()->GetSubsystem<UGameDiscsSubsystem>()->Discs();
	Discs.Rescan();
	const bool bFirst = Discs.Library().PlayableDisc(1) != nullptr;
	const bool bSecond = Discs.Library().PlayableDisc(2) != nullptr;
	// Discs added through the picker may come one at a time: the player is not hurried past the other.
	const bool bWaitForOther = UDeviceFilesSubsystem::UsesPicker() && bFirst != bSecond;
	if (bWaitForOther && !bContinueOffered)
	{
		ShowDiscsPicked(true);
		return;
	}
	if (bWaitForOther || (!bFirst && !bSecond))
	{
		if (NoticeBelowText)
		{
			NoticeBelow->SetText(NoticeBelowText());
		}
		else
		{
			NoticeText->SetText(DiscsMissing());
		}
		return;
	}
	GetWorldTimerManager().ClearTimer(LookAgain);
	HideNotice();
	StartGame();
}

void AWeltallGameMode::ContinueWithOneDisc()
{
	GetWorldTimerManager().ClearTimer(LookAgain);
	HideNotice();
	StartGame();
}

void AWeltallGameMode::FollowTransfer()
{
	const Weltall::FTransferStatus Status = GetGameInstance()->GetSubsystem<UDeviceFilesSubsystem>()->Status();
	if (Status.Revision == TransferSeen)
	{
		return;
	}
	TransferSeen = Status.Revision;
	if (Weltall::IsDiscTransfer(Status.Kind) && Status.State == Weltall::ETransferState::Done && GetWorldTimerManager().IsTimerActive(LookAgain))
	{
		LookForDiscs();
	}
	if (NoticeBelow && NoticeBelowText)
	{
		NoticeBelow->SetText(NoticeBelowText());
	}
}

void AWeltallGameMode::ShowNotice(const FText& Text, bool bOverPicture, TArray<FNoticeButton> Buttons, TFunction<FText()> Below)
{
	if (UDeviceFilesSubsystem::UsesPicker())
	{
		Buttons.Add({TextOf(std::string(Weltall::OptionsText::Window::Exit)), [this]() { QuitGame(); }});
	}
	HideNotice();
	const FGameNotice Shown = MakeGameNotice(Text, bOverPicture, MoveTemp(Buttons));
	Notice = Shown.Widget;
	NoticeText = Shown.Text;
	NoticeBelow = Shown.Below;
	NoticeBelowText = MoveTemp(Below);
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->AddViewportWidgetContent(Shown.Widget);
	}
	if (!Shown.Buttons.IsEmpty())
	{
		NoticeButton = Shown.Buttons[0];
		FollowInput();
		// A controller or a keyboard presses the buttons too.
		FSlateApplication::Get().SetAllUserFocus(Shown.Buttons[0], EFocusCause::SetDirectly);
	}
	if (NoticeBelow && NoticeBelowText)
	{
		TransferSeen = GetGameInstance()->GetSubsystem<UDeviceFilesSubsystem>()->Status().Revision;
		NoticeBelow->SetText(NoticeBelowText());
		GetWorldTimerManager().SetTimer(FollowCopy, this, &AWeltallGameMode::FollowTransfer, 0.2f, true);
	}
}

void AWeltallGameMode::HideNotice()
{
	if (!Notice)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(FollowCopy);
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->RemoveViewportWidgetContent(Notice.ToSharedRef());
	}
	Notice.Reset();
	NoticeText.Reset();
	NoticeBelow.Reset();
	NoticeBelowText.Reset();
	if (NoticeButton)
	{
		NoticeButton.Reset();
		FollowInput();
	}
}

bool AWeltallGameMode::WantsFreeMouse() const
{
	const Weltall::FDisplayOptions& Display = GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>()->Settings().Display;
	return FPlatformProperties::SupportsWindowedMode() && !Display.bFullScreen && Display.WindowMouse == Weltall::EWindowMouse::Free;
}

void AWeltallGameMode::FollowInput()
{
	bMouseFree = WantsFreeMouse();
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player == nullptr)
	{
		return;
	}
#if PLATFORM_ANDROID
	// A touch reaches a notice's buttons through the game's own input.
	const bool bPointer = false;
#else
	const bool bPointer = NoticeButton.IsValid() || GetGameInstance()->GetSubsystem<UGameDiscsSubsystem>()->IsChoosingFolder();
#endif
	if (bPointer || bMouseFree)
	{
		FInputModeGameAndUI Mode;
		if (NoticeButton)
		{
			Mode.SetWidgetToFocus(NoticeButton);
		}
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(!bPointer);
		Player->SetInputMode(Mode);
	}
	else
	{
		Player->SetInputMode(FInputModeGameOnly());
	}
	Player->SetShowMouseCursor(bPointer || bMouseFree);
}

FText AWeltallGameMode::DiscsMissing() const
{
	const std::filesystem::path SettingsFile = PlayerProfile().SettingsFile();
	return TextOf(Weltall::DiscsMissingText(GetGameInstance()->GetSubsystem<UGameDiscsSubsystem>()->Discs(), FolderDialog::IsAvailable() ? nullptr : &SettingsFile));
}

FText AWeltallGameMode::DiscsAdded() const
{
	const UGameInstance* Game = GetGameInstance();
	return TextOf(Weltall::DiscsAddedText(Game->GetSubsystem<UDeviceFilesSubsystem>()->Status(), Game->GetSubsystem<UGameDiscsSubsystem>()->Discs()));
}

void AWeltallGameMode::ShowStopped(const Weltall::FError& Error, bool bStarted)
{
	const std::string Version(TCHAR_TO_UTF8(*GameVersion()));
	if (!UDeviceFilesSubsystem::UsesPicker())
	{
		const std::filesystem::path Log = LogFile();
		ShowNotice(TextOf(Weltall::GameStoppedText(Error, bStarted, &Log, Version)), bStarted);
		return;
	}
	UDeviceFilesSubsystem* Picker = GetGameInstance()->GetSubsystem<UDeviceFilesSubsystem>();
	TArray<FNoticeButton> Buttons;
	Buttons.Add({TextOf(std::string(Weltall::OptionsText::Stop::SaveLogButton)), [Picker]() { Picker->Start(Weltall::EDeviceTransfer::Log); }});
	ShowNotice(TextOf(Weltall::GameStoppedText(Error, bStarted, nullptr, Version)), bStarted, MoveTemp(Buttons),
		[Picker]() { return TextOf(Weltall::LogSavedText(Picker->Status())); });
}

void AWeltallGameMode::QuitGame()
{
#if PLATFORM_ANDROID
	JNIEnv* Env = FAndroidApplication::GetJavaEnv();
	static const jmethodID Finish = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "finishAndRemoveTask", "()V", false);
	FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Finish);
#else
	UKismetSystemLibrary::QuitGame(GetWorld(), nullptr, EQuitPreference::Quit, false);
#endif
}

bool AWeltallGameMode::StartGame()
{
	UGameInstance* Game = GetGameInstance();
	UGameDiscsSubsystem* DiscFolders = Game->GetSubsystem<UGameDiscsSubsystem>();
	Weltall::FGameDiscs& Discs = DiscFolders->Discs();
	// The notices shown without a game are in the menus' language too.
	Weltall::SetMenuLanguage(Weltall::ShownMenuLanguage(Game->GetSubsystem<UPlayerSettingsSubsystem>()->Settings().MenuLanguage, Discs.Library().PlayedLanguage()));
	Game->GetSubsystem<USaveStoreSubsystem>()->Open(Discs.Library().PlayedEdition());
	const Weltall::FIso9660* Disc = Discs.StartDisc();
	if (Disc == nullptr)
	{
		return false;
	}
	Game->GetSubsystem<UGameWindowSubsystem>()->ShowGameIcon(*Disc);
	// The discs found since the game started (the first, looked for again) take the mods' files and the player's assets before they are read.
	const Weltall::FPlayerMods& Mods = Game->GetSubsystem<UGameModsSubsystem>()->Mods();
	Mods.GiveTo(Discs.Library());
	Weltall::FPlayerAssets* Assets = &Game->GetSubsystem<UGameAssetsSubsystem>()->Assets();
	Assets->GiveToDiscs();
	// The game runs from power-on, its sound started with it and started again when the console restarts.
	UGameSoundSubsystem* Sound = Game->GetSubsystem<UGameSoundSubsystem>();
	FGameLoopScreen::FStartSound StartSound = [Sound, Disc]() { return Sound->Start(*Disc) ? Sound->Session() : nullptr; };
	UPlayerSettingsSubsystem* Settings = Game->GetSubsystem<UPlayerSettingsSubsystem>();
	// Disc 2 is read beside disc 1 when the player has it, so the disc change's "INSERT DISC 2" is only confirmed;
	// without it the Games folder is looked in again as the game asks for it, as it is for disc 1 when the game
	// starts from disc 2 (its New Game and disc 1's saves ask for disc 1).
	auto Started = FGameLoopScreen::PowerOn(*Disc, MoveTemp(StartSound), Settings->Settings(), Discs.OtherDisc());
	if (!Started)
	{
		UE_LOG(LogWeltall, Error, TEXT("The game cannot start: %hs"), Started.Error().Message.c_str());
		ShowStopped(Started.Error(), false);
		return true;
	}
	const TSharedRef<FGameLoopScreen> Screen = *Started;
	Weltall::FGameServices Services;
	Services.Settings = &Settings->Keeper();
	Services.Discs = &Discs;
	Services.Mods = &Mods;
	Services.Saves = &Game->GetSubsystem<USaveStoreSubsystem>()->Store();
	Services.States = &Game->GetSubsystem<USaveStoreSubsystem>()->States();
	Services.Glyphs = Game->GetSubsystem<UButtonGlyphSubsystem>();
	Services.Keys = Game->GetSubsystem<UKeyListenerSubsystem>();
	Services.Assets = Assets;
	Services.DiscsLookedFor = [Assets]() { Assets->GiveToDiscs(); };
	Services.DeviceFiles = Game->GetSubsystem<UDeviceFilesSubsystem>()->Files();
	Services.DiscFolder = DiscFolders->FolderChooser();
	Services.Updates = Game->GetSubsystem<UUpdatesSubsystem>()->Updates();
	Services.Achievements = Game->GetSubsystem<UAchievementsSubsystem>()->Achievements();
	Services.Typing = Game->GetSubsystem<UAchievementsSubsystem>()->Typing();
	Services.DisplayModes = [Window = Game->GetSubsystem<UGameWindowSubsystem>()]() { return Window->Modes(); };
	Services.Quit = [Mode = TWeakObjectPtr<AWeltallGameMode>(this)]()
	{
		if (AWeltallGameMode* Playing = Mode.Get())
		{
			Playing->QuitGame();
		}
	};
	Services.Stopped = [Mode = TWeakObjectPtr<AWeltallGameMode>(this)](const Weltall::FError& Error)
	{
		if (AWeltallGameMode* Playing = Mode.Get())
		{
			Playing->ShowStopped(Error, true);
		}
	};
	Weltall::GiveServices(Screen->Run(), MoveTemp(Services));
	Game->GetSubsystem<UGameScreenSubsystem>()->Show(Screen);
	SettingsChanged = Settings->OnSettingsChanged.AddWeakLambda(this, [this, Settings, Weak = Screen.ToWeakPtr()]()
	{
		if (WantsFreeMouse() != bMouseFree)
		{
			FollowInput();
		}
		if (const TSharedPtr<FGameLoopScreen> Shown = Weak.Pin())
		{
			Shown->Run().ApplySettings(Settings->Settings());
		}
	});
	return true;
}

void AWeltallGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(LookAgain);
	HideNotice();
	GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>()->OnSettingsChanged.Remove(SettingsChanged);
	GetGameInstance()->GetSubsystem<UGameDiscsSubsystem>()->OnChoosingChanged.Remove(ChoosingChanged);
	GetGameInstance()->GetSubsystem<UGameScreenSubsystem>()->Close();
	Super::EndPlay(EndPlayReason);
}
