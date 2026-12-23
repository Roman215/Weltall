#include "Kit/Vibration.h"

#import <UIKit/UIKit.h>

namespace SdlKit
{
	void VibrateForTouch()
	{
		static UIImpactFeedbackGenerator* const Generator = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
		[Generator impactOccurred];
		// Awake for the next, which then comes without delay.
		[Generator prepare];
	}
}
