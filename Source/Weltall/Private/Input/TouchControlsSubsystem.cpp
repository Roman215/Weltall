#include "Input/TouchControlsSubsystem.h"

#include "Engine/GameInstance.h"
#include "HAL/PlatformMisc.h"
#include "Input/ButtonGlyphSubsystem.h"
#include "Input/KeyListenerSubsystem.h"
#include "Shell/PlayerSettingsSubsystem.h"

void UTouchControlsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UButtonGlyphSubsystem>();
	Collection.InitializeDependency<UPlayerSettingsSubsystem>();
}

const Weltall::FControlBindings& UTouchControlsSubsystem::Controls() const
{
	return GetGameInstance()->GetSubsystem<UPlayerSettingsSubsystem>()->Settings().Controls;
}

void UTouchControlsSubsystem::FollowWindow(const FIntPoint& Size)
{
	if (Size.X > 0 && Size.Y > 0 && Pad.Follow(static_cast<float>(Size.X) / static_cast<float>(Size.Y), Controls().TouchMovement))
	{
		if (UKeyListenerSubsystem* Listener = GetGameInstance()->GetSubsystem<UKeyListenerSubsystem>())
		{
			Listener->ForgetTouch();
		}
	}
}

void UTouchControlsSubsystem::Touch(const FTouchId& Finger, ETouchType::Type Type, const FVector2D& Location, const FIntPoint& WindowSize)
{
	FollowWindow(WindowSize);
	if (WindowSize.Y <= 0)
	{
		return;
	}
	const uint64 Id = static_cast<uint64>(static_cast<uint32>(Finger.GetDeviceId().GetId())) << 32 | static_cast<uint32>(Finger.GetIndex());
	const float X = static_cast<float>(Location.X) / static_cast<float>(WindowSize.Y);
	const float Y = static_cast<float>(Location.Y) / static_cast<float>(WindowSize.Y);
	const uint16 Before = Pad.HeldButtons();
	switch (Type)
	{
	case ETouchType::Began:
		if (Pad.Press(Id, X, Y) && Controls().bTouchVibration)
		{
			FPlatformMisc::TriggerMobileHaptics();
		}
		break;
	case ETouchType::Ended:
		Pad.Release(Id);
		break;
	default:
		Pad.Move(Id, X, Y);
		break;
	}
	if (UKeyListenerSubsystem* Listener = GetGameInstance()->GetSubsystem<UKeyListenerSubsystem>(); Listener != nullptr && IsShown())
	{
		Listener->TouchButtonsChanged(Pad, Before, Controls());
	}
}

bool UTouchControlsSubsystem::IsShown() const
{
	const UButtonGlyphSubsystem* Glyphs = GetGameInstance()->GetSubsystem<UButtonGlyphSubsystem>();
	return Glyphs != nullptr && Glyphs->IsTouchInUse();
}

Weltall::FPadState UTouchControlsSubsystem::TakeHeld()
{
	if (!IsShown())
	{
		if (Pad.HeldButtons() != 0)
		{
			if (UKeyListenerSubsystem* Listener = GetGameInstance()->GetSubsystem<UKeyListenerSubsystem>())
			{
				Listener->ForgetTouch();
			}
		}
		ResetTouches();
		return {};
	}
	return Pad.Take(Controls());
}

Weltall::FTouchControlsDraw UTouchControlsSubsystem::Draw(const FIntPoint& WindowSize)
{
	if (!IsShown())
	{
		return {};
	}
	FollowWindow(WindowSize);
	return Weltall::DrawTouchPad(Pad, WindowSize.Y, Controls().TouchOpacity);
}
