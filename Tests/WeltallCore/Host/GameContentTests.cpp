#include "Host/GameContent.h"
#include "Menu/MenuProgram.h"
#include "Mods/ExpansionMods.h"
#include "Story/StoryLibrary.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

namespace
{
	/** The port's content in the checkout. */
	const FContentFolder& PortContent()
	{
		static const FContentFolder Content(std::filesystem::path(WELTALL_STORY_DIR).parent_path());
		return Content;
	}
}

TEST_CASE("The port's story is read from its content in its packs' order", "[Host]")
{
	const auto Read = ReadStory(PortContent());
	REQUIRE(Read);
	const auto Whole = FStoryPacks::Read(WELTALL_STORY_DIR);
	REQUIRE(Whole);
	CHECK(Read->DocumentCount() == Whole->DocumentCount());
	REQUIRE(Read->Documents().size() == Whole->Documents().size());
	for (std::size_t Index = 0; Index < Read->Documents().size(); ++Index)
	{
		CHECK(Read->Documents()[Index].Name == Whole->Documents()[Index].Name);
	}

	const Testing::FTestFolder Folder("WeltallContentStory");
	Folder.Put("Story/a/.hidden.txt", "nonsense");
	Folder.Put("Story/.trash/x.txt", "nonsense");
	Folder.Put("Story/a/notes.md", "nonsense");
	Folder.Put("Story/loose.txt", "nonsense");
	const FContentFolder Content(Folder.Path);
	CHECK(ReadStory(Content));
	Folder.Put("Story/a/broken.txt", "nonsense");
	const auto Broken = ReadStory(Content);
	REQUIRE_FALSE(Broken);
	CHECK(Broken.Error().Message.starts_with("a/broken.txt"));
}

TEST_CASE("The example scenes copy into Mods as an expansion that plays", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallExampleScenes");
	const std::filesystem::path Mods = Folder.Path / "Mods";
	REQUIRE(HasExampleScenes(PortContent()));
	CHECK(CopyExampleScenes(PortContent(), Mods, false, nullptr) == EExampleScenesCopy::Copied);

	// Read back as the game reads the Mods folder: an expansion of the examples' folder, with their documents.
	auto Port = ReadStory(PortContent());
	REQUIRE(Port);
	const std::vector<FExpansionMod> Found = FindExpansionMods(Mods);
	REQUIRE(Found.size() == 1);
	CHECK(Found.front().Folder == ExamplesFolder);
	CHECK(Found.front().Info.Name == "Disc 2 examples");
	const FStoryLibrary Library(*Port, Found);
	const FStoryLibrary::FExpansion* Examples = Library.Expansion(ExamplesFolder);
	REQUIRE(Examples != nullptr);
	CHECK(Examples->Packs->WayBack() != nullptr);

	// A copy there already is kept, the player's changes with it, unless the copy is to replace it.
	const std::filesystem::path Notes = std::filesystem::path("Mods") / ExamplesFolder / "disc2" / "notes.txt";
	Folder.Put(Notes, "Mine.");
	CHECK(CopyExampleScenes(PortContent(), Mods, false, nullptr) == EExampleScenesCopy::AlreadyThere);
	CHECK(Folder.Read(Notes) == "Mine.");
	CHECK(CopyExampleScenes(PortContent(), Mods, true, nullptr) == EExampleScenesCopy::Copied);
	CHECK(Folder.Read(Notes) == "(none)");
	CHECK(FindExpansionMods(Mods).size() == 1);
}

TEST_CASE("Content without example scenes copies none", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallNoExamples");
	const FContentFolder Content(Folder.Path);
	CHECK_FALSE(HasExampleScenes(Content));
	int32 Warnings = 0;
	CHECK(CopyExampleScenes(Content, Folder.Path / "Mods", true, [&Warnings](EReport Kind, const std::string&) { Warnings += Kind == EReport::Warning; })
		== EExampleScenesCopy::Failed);
	CHECK(Warnings == 1);
	CHECK_FALSE(std::filesystem::exists(Folder.Path / "Mods"));
}
