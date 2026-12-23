#include "GameFramework/InputSettings.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FViewAxesTest, "Weltall.Input.TheEngineLeavesTheMouseAndTheSticksAsTheyAre",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FViewAxesTest::RunTest(const FString&)
{
	const UInputSettings* Settings = GetDefault<UInputSettings>();
	TestFalse(TEXT("The mouse is scaled by the field of view"), Settings->bEnableFOVScaling);
	for (const FKey& Key : {EKeys::MouseX, EKeys::MouseY, EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY})
	{
		// The engine's own entry stands before the game's, and the last one of a key counts.
		const int32 Last = Settings->AxisConfig.FindLastByPredicate([&Key](const FInputAxisConfigEntry& Entry) { return Entry.AxisKeyName == Key.GetFName(); });
		if (!TestNotEqual(FString::Printf(TEXT("%s has an entry"), *Key.ToString()), Last, static_cast<int32>(INDEX_NONE)))
		{
			continue;
		}
		const FInputAxisProperties& Axis = Settings->AxisConfig[Last].AxisProperties;
		TestEqual(FString::Printf(TEXT("%s's dead zone"), *Key.ToString()), Axis.DeadZone, 0.0f);
		TestEqual(FString::Printf(TEXT("%s's sensitivity"), *Key.ToString()), Axis.Sensitivity, 1.0f);
		TestEqual(FString::Printf(TEXT("%s's exponent"), *Key.ToString()), Axis.Exponent, 1.0f);
		TestFalse(FString::Printf(TEXT("%s is turned round"), *Key.ToString()), Axis.bInvert != 0);
	}
	return true;
}

#endif
