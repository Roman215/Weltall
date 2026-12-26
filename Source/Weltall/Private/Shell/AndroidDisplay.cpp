#include "Shell/AndroidDisplay.h"

#include "CoreMinimal.h"

#if PLATFORM_ANDROID
#include "Android/AndroidPlatformFramePacer.h"
#include "Android/AndroidPlatformMisc.h"
#include "Android/AndroidWindow.h"
#include "HAL/IConsoleManager.h"
#include "WeltallLog.h"

#include <array>

namespace
{
	/** The heights offered besides the screen's own. */
	constexpr std::array<int32, 4> PictureHeights{540, 720, 1080, 1440};

	/** The frame rates offered besides the screen's own. */
	constexpr std::array<int32, 5> CommonFrameRates{30, 60, 90, 120, 144};

	Weltall::FDisplaySize ScreenSize()
	{
		Weltall::FDisplaySize Size;
		FAndroidWindow::CalculateSurfaceSize(Size.Width, Size.Height);
		return Size;
	}
}
#endif

std::vector<Weltall::FDisplaySize> AndroidDisplay::PictureSizes()
{
	std::vector<Weltall::FDisplaySize> Sizes;
#if PLATFORM_ANDROID
	const Weltall::FDisplaySize Screen = ScreenSize();
	if (!Screen.IsSet())
	{
		return Sizes;
	}
	for (const int32 Height : PictureHeights)
	{
		if (Height < Screen.Height)
		{
			// As the engine works a height out (AndroidWindowUtils.h): in the screen's shape, down to a whole eight.
			const int32 Width = FMath::TruncToInt32(static_cast<float>(Height) * (static_cast<float>(Screen.Width) / static_cast<float>(Screen.Height)) + 0.5f);
			Sizes.push_back({Width / 8 * 8, Height / 8 * 8});
		}
	}
	Sizes.push_back(Screen);
#endif
	return Sizes;
}

void AndroidDisplay::DrawAt(const Weltall::FDisplaySize& Chosen)
{
#if PLATFORM_ANDROID
	IConsoleVariable* Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MobileContentScaleFactor"));
	IConsoleVariable* Height = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Mobile.DesiredResY"));
	if (!Chosen.IsSet() || Scale == nullptr || Height == nullptr)
	{
		return;
	}
	// The engine gives its window the new size only for values set as a console does. A scale of 0 is the screen's own size.
	Scale->Set(0.0f, ECVF_SetByConsole);
	Height->Set(Chosen.Height < ScreenSize().Height ? Chosen.Height : 0, ECVF_SetByConsole);
#endif
}

std::vector<int32> AndroidDisplay::FrameRates()
{
	std::vector<int32> Rates;
#if PLATFORM_ANDROID
	if (!FPlatformRHIFramePacer::IsEnabled())
	{
		return Rates;
	}
	int32 Fastest = 0;
	for (const int32 Rate : FAndroidMisc::GetSupportedNativeDisplayRefreshRates())
	{
		if (Rate > Fastest && FPlatformRHIFramePacer::SupportsFramePace(Rate))
		{
			Fastest = Rate;
		}
	}
	for (const int32 Rate : CommonFrameRates)
	{
		if (Rate < Fastest && FPlatformRHIFramePacer::SupportsFramePace(Rate))
		{
			Rates.push_back(Rate);
		}
	}
	if (Fastest > 0)
	{
		Rates.push_back(Fastest);
	}
#endif
	return Rates;
}

void AndroidDisplay::FollowRefreshRate(int32 Most)
{
#if PLATFORM_ANDROID
	const std::vector<int32> Rates = FrameRates();
	if (Rates.empty())
	{
		return;
	}
	int32 Rate = Most > 0 ? Rates.front() : Rates.back();
	for (const int32 Offered : Rates)
	{
		Rate = Offered <= Most ? Offered : Rate;
	}
	const int32 Requested = FPlatformRHIFramePacer::SetFramePace(Rate);
	UE_LOG(LogWeltall, Display, TEXT("Android display frame pace: %d fps"), Requested);
#endif
}
