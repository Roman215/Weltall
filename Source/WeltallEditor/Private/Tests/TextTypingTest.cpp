#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Shell/AchievementsSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTextTypingTest, "Weltall.Input.LettersTypedAreTheMenusTextWhileItAsksForOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTextTypingTest::RunTest(const FString&)
{
	UAchievementsSubsystem* Achievements = NewObject<UAchievementsSubsystem>(NewObject<UGameInstance>());
	Weltall::IMenuTyping* Typing = Achievements->Typing();
	const auto Text = [Typing]() { return FString(UTF8_TO_TCHAR(Typing->Text().c_str())); };
	TestFalse(TEXT("Nothing is typed before the menu asks"), Achievements->IsTyping());
	Achievements->TypeLetter(TEXT('a'));
	TestEqual(TEXT("A letter before is lost"), Text(), FString());

	Typing->Start("", false);
	TestTrue(TEXT("The menu asks"), Achievements->IsTyping());
	const FString Typed = FString(TEXT("Fei")) + TCHAR(0x00E9);
	for (const TCHAR Letter : Typed)
	{
		Achievements->TypeLetter(Letter);
	}
	TestEqual(TEXT("Its letters come whole"), Text(), Typed);
	// Windows sends Enter's and Control+V's codes as letters too.
	Achievements->TypeLetter(TCHAR('\b'));
	Achievements->TypeLetter(TCHAR('\r'));
	Achievements->TypeLetter(TCHAR(22));
	TestEqual(TEXT("Backspace takes the last, a key's code is none"), Text(), FString(TEXT("Fei")));
	Typing->Stop();
	TestFalse(TEXT("The menu asks no more"), Achievements->IsTyping());
	return true;
}

#endif
