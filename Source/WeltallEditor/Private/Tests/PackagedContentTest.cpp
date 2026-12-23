#include "Misc/AutomationTest.h"
#include "Shell/PackagedContent.h"

#include <algorithm>

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPackagedContentTest, "Weltall.Shell.ThePortsStoryAndExampleScenesAreReadThroughTheEnginesFiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPackagedContentTest::RunTest(const FString&)
{
	const Weltall::IGameContent& Content = PackagedContent();
	const auto Story = Weltall::ReadStory(Content);
	if (!TestTrue(TEXT("The story reads"), Story.HasValue())) return false;
	TestTrue(TEXT("with its documents"), Story->DocumentCount() > 0);
	TestTrue(TEXT("The example scenes are there"), Weltall::HasExampleScenes(Content));
	const std::vector<std::string> Examples = Content.Files("Examples");
	TestTrue(TEXT("with the files of their folders"), std::any_of(Examples.begin(), Examples.end(), [](const std::string& File) { return File.starts_with("disc2/"); }));
	TestFalse(TEXT("A file that is not there is an error"), Content.Read("Examples/none.txt").HasValue());
	return true;
}

#endif
