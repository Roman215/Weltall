#include "Shell/AndroidDisplay.h"

#include "CoreMinimal.h"

#if PLATFORM_ANDROID
#include "Android/AndroidPlatformFramePacer.h"
#include "Android/AndroidPlatformMisc.h"
#include "WeltallLog.h"
#endif

void AndroidDisplay::FollowRefreshRate()
{
#if PLATFORM_ANDROID
	if (!FPlatformRHIFramePacer::IsEnabled())
	{
		return;
	}
	int32 Fastest = 0;
	for (const int32 Rate : FAndroidMisc::GetSupportedNativeDisplayRefreshRates())
	{
		if (Rate > Fastest && FPlatformRHIFramePacer::SupportsFramePace(Rate))
		{
			Fastest = Rate;
		}
	}
	if (Fastest > 0)
	{
		const int32 Requested = FPlatformRHIFramePacer::SetFramePace(Fastest);
		UE_LOG(LogWeltall, Display, TEXT("Android display frame pace: %d fps"), Requested);
	}
#endif
}
