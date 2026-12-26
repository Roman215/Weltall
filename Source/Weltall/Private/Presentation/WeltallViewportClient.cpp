#include "Presentation/WeltallViewportClient.h"

#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/TouchControlsSubsystem.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/TouchControlsRendering.h"
#include "RenderingThread.h"
#include "Screens/GameScreen.h"
#include "Screens/GameScreenSubsystem.h"
#include "Shell/AchievementsSubsystem.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "Shell/AndroidDisplay.h"
#include "Shell/GraphicsStart.h"
#include "UnrealClient.h"

void UWeltallViewportClient::Init(FWorldContext& WorldContext, UGameInstance* OwningGameInstance, bool bCreateNewAudioDevice)
{
	Super::Init(WorldContext, OwningGameInstance, bCreateNewAudioDevice);
	bDisableWorldRendering = true;
	FollowRefreshRate();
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
	const UPlayerSettingsSubsystem* Settings = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>() : nullptr;
	AndroidDisplay::FollowRefreshRate(Settings != nullptr ? Settings->Settings().Display.FrameRate : 0);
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

UAchievementsSubsystem* UWeltallViewportClient::Typist() const
{
	UAchievementsSubsystem* Achievements = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UAchievementsSubsystem>() : nullptr;
	return Achievements != nullptr && Achievements->IsTyping() ? Achievements : nullptr;
}

bool UWeltallViewportClient::InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character)
{
	if (UAchievementsSubsystem* Taker = Typist())
	{
		Taker->TypeLetter(Character);
		return true;
	}
	return Super::InputChar(InViewport, ControllerId, Character);
}

bool UWeltallViewportClient::InputKey(const FInputKeyEventArgs& EventArgs)
{
	if (UAchievementsSubsystem* Taker = EventArgs.Key == EKeys::V && EventArgs.Event == IE_Pressed ? Typist() : nullptr)
	{
		// Without Alt: the two together type a letter of some keyboards.
		const FModifierKeysState Held = FSlateApplication::Get().GetModifierKeys();
		if ((Held.IsControlDown() || Held.IsCommandDown()) && !Held.IsAltDown())
		{
			Taker->Paste();
		}
	}
	return Super::InputKey(EventArgs);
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
