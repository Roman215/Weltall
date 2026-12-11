#include "Presentation/WeltallViewportClient.h"

#include "Engine/GameInstance.h"
#include "Input/TouchControlsSubsystem.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/TouchControlsRendering.h"
#include "RenderingThread.h"
#include "Screens/GameScreen.h"
#include "Screens/GameScreenSubsystem.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "Shell/AndroidDisplay.h"
#include "UnrealClient.h"

#if PLATFORM_MAC
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SViewport.h"
#endif

void UWeltallViewportClient::Init(FWorldContext& WorldContext, UGameInstance* OwningGameInstance, bool bCreateNewAudioDevice)
{
	Super::Init(WorldContext, OwningGameInstance, bCreateNewAudioDevice);
	bDisableWorldRendering = true;
	AndroidDisplay::FollowRefreshRate();
	FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddUObject(this, &UWeltallViewportClient::FollowRefreshRate);
	if (!GIsEditor && FApp::CanEverRender())
	{
		OnToggleFullscreen().AddUObject(this, &UWeltallViewportClient::KeepFullscreen);
	}
}

void UWeltallViewportClient::BeginDestroy()
{
	FCoreDelegates::ApplicationHasEnteredForegroundDelegate.RemoveAll(this);
	Super::BeginDestroy();
}

void UWeltallViewportClient::FollowRefreshRate()
{
	AndroidDisplay::FollowRefreshRate();
}

void UWeltallViewportClient::KeepFullscreen(bool bFullscreen)
{
	if (UPlayerSettingsSubsystem* Settings = GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>())
	{
		Weltall::FPlayerSettings Updated = Settings->Settings();
		Updated.Display.bFullScreen = bFullscreen;
		Settings->Change(Updated);
	}
}

#if PLATFORM_MAC
bool UWeltallViewportClient::LeavesMouseFree() const
{
	return !GIsEditor && Viewport != nullptr && !Viewport->IsFullscreen();
}

void UWeltallViewportClient::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UGameInstance* Game = GetGameInstance();
	APlayerController* Player = Game != nullptr ? Game->GetFirstLocalPlayerController() : nullptr;
	const TSharedPtr<SViewport> Widget = GetGameViewportWidget();
	if (GIsEditor || Player == nullptr || Player->GetLocalPlayer() == nullptr || !Widget.IsValid() || Viewport == nullptr)
	{
		return;
	}
	// Full screen holds the mouse as the engine does by default, so that moving it turns the view. In a window the pointer
	// stays free to leave it, and is held only while a button is down.
	const bool bFree = LeavesMouseFree();
	if (bFree == (GetMouseCaptureMode() == EMouseCaptureMode::CaptureDuringMouseDown))
	{
		return;
	}
	Player->SetShowMouseCursor(bFree);
	if (bFree)
	{
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(Widget);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(true);
		Player->SetInputMode(Mode);
	}
	else
	{
		SetHideCursorDuringCapture(false);
		Player->SetInputMode(FInputModeGameOnly());
		// Without this the mouse would be held only from the next click.
		const TSharedRef<SViewport> Held = Widget.ToSharedRef();
		Player->GetLocalPlayer()->GetSlateOperations().CaptureMouse(Held).UseHighPrecisionMouseMovement(Held);
	}
}

bool UWeltallViewportClient::InputAxis(const FInputKeyEventArgs& EventArgs)
{
	const bool bMovement = EventArgs.Key == EKeys::MouseX || EventArgs.Key == EKeys::MouseY;
	if (bMovement && LeavesMouseFree() && !Viewport->KeyState(EKeys::RightMouseButton))
	{
		return true;
	}
	return Super::InputAxis(EventArgs);
}
#endif

void UWeltallViewportClient::Draw(FViewport* InViewport, FCanvas* SceneCanvas)
{
	// Without world rendering this only clears the viewport and queues the engine's own overlays,
	// which are drawn after the screen.
	Super::Draw(InViewport, SceneCanvas);

	const UGameInstance* Game = GetGameInstance();
	const UGameScreenSubsystem* Screens = Game != nullptr ? Game->GetSubsystem<UGameScreenSubsystem>() : nullptr;
	TSharedPtr<const IScreenFrame> Frame = Screens != nullptr ? Screens->CaptureFrame() : nullptr;
	const UPlayerSettingsSubsystem* Settings = Game != nullptr ? Game->GetSubsystem<UPlayerSettingsSubsystem>() : nullptr;
	const Weltall::FDisplayOptions Options = Settings != nullptr ? Settings->Settings().Display : Weltall::FDisplayOptions{};
	const FIntPoint Size = InViewport->GetSizeXY();
	FTouchControlsDrawn Touch;
	if (UTouchControlsSubsystem* Controls = Game != nullptr ? Game->GetSubsystem<UTouchControlsSubsystem>() : nullptr)
	{
		Controls->Draw(Size, Touch);
	}
	ENQUEUE_RENDER_COMMAND(DrawGameScreen)([InViewport, Frame = MoveTemp(Frame), Size, Options, Touch = MoveTemp(Touch)](FRHICommandListImmediate& RHICmdList)
	{
		FRHITexture* Target = InViewport->GetRenderTargetTexture();
		if (Target == nullptr)
		{
			return;
		}
		FRDGBuilder GraphBuilder(RHICmdList);
		FRDGTextureRef Output = RegisterExternalTexture(GraphBuilder, Target, TEXT("GameViewport"));
		GraphBuilder.SetTextureAccessFinal(Output, ERHIAccess::RTV);
		AddDisplayFramePasses(GraphBuilder, Output, FIntRect(FIntPoint::ZeroValue, Size.ComponentMin(Output->Desc.Extent)), Options, Frame.Get(),
			!Touch.Controls.IsEmpty() && Touch.Opacity > 0.0f);
		AddTouchControlsPasses(GraphBuilder, Output, Touch);
		GraphBuilder.Execute();
	});
}

bool UWeltallViewportClient::InputTouch(FViewport* const InViewport, const FTouchId TouchId, const ETouchType::Type Type, const FVector2D& TouchLocation,
	const float Force, const uint64 Timestamp)
{
	UTouchControlsSubsystem* Controls = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UTouchControlsSubsystem>() : nullptr;
	if (Controls == nullptr || InViewport == nullptr)
	{
		return Super::InputTouch(InViewport, TouchId, Type, TouchLocation, Force, Timestamp);
	}
	Controls->Touch(TouchId, Type, TouchLocation, InViewport->GetSizeXY());
	return true;
}
