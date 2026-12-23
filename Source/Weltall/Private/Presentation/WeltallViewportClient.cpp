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
#include "Shell/GraphicsStart.h"
#include "UnrealClient.h"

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
		Settings->Keeper().Change(Updated);
	}
}

void UWeltallViewportClient::Draw(FViewport* InViewport, FCanvas* SceneCanvas)
{
	GraphicsStart::CountFrame();
	// Without world rendering this only clears the viewport and queues the engine's own overlays,
	// which are drawn after the screen.
	Super::Draw(InViewport, SceneCanvas);

	const UGameInstance* Game = GetGameInstance();
	const UGameScreenSubsystem* Screens = Game != nullptr ? Game->GetSubsystem<UGameScreenSubsystem>() : nullptr;
	TSharedPtr<const IScreenFrame> Frame = Screens != nullptr ? Screens->CaptureFrame() : nullptr;
	const UPlayerSettingsSubsystem* Settings = Game != nullptr ? Game->GetSubsystem<UPlayerSettingsSubsystem>() : nullptr;
	const Weltall::FDisplayOptions Options = Settings != nullptr ? Settings->Settings().Display : Weltall::FDisplayOptions{};
	const FIntPoint Size = InViewport->GetSizeXY();
	UTouchControlsSubsystem* Controls = Game != nullptr ? Game->GetSubsystem<UTouchControlsSubsystem>() : nullptr;
	Weltall::FTouchControlsDraw Touch = Controls != nullptr ? Controls->Draw(Size) : Weltall::FTouchControlsDraw{};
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
			Touch.IsShown());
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
