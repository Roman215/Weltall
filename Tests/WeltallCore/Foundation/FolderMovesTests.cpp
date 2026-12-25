#include "Foundation/FolderMoves.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <system_error>

using namespace Weltall;

namespace
{
	namespace fs = std::filesystem;
}

TEST_CASE("Folders move together: where one cannot, those before it are put back", "[Foundation]")
{
	const Testing::FTestFolder Folder("WeltallFolderMoves");
	Folder.Put("A/Inner/file", "a");
	Folder.Put("A/Kept", "mine");
	Folder.Put("B/file", "b");
	Folder.Put("New/A/Kept", "theirs");
	Folder.Put("Blocked", "a file");
	const std::array<FFolderMove, 2> Moves{{{Folder.Path / "A", Folder.Path / "New" / "A"}, {Folder.Path / "B", Folder.Path / "Blocked" / "B"}}};

	const std::optional<FError> Failed = MoveFolders(Moves);
	REQUIRE(Failed);
	CHECK(Failed->Message.find("cannot move") != std::string::npos);
	CHECK(Folder.Read("A/Inner/file") == "a");
	CHECK(Folder.Read("A/Kept") == "mine");
	CHECK(Folder.Read("B/file") == "b");
	CHECK(Folder.Read("New/A/Kept") == "theirs");
	CHECK_FALSE(fs::exists(Folder.Path / "New" / "A" / "Inner"));

	// The one that blocked gone, they move; a name taken at the new place keeps its file, and a folder that is not there is no fault.
	fs::remove(Folder.Path / "Blocked");
	REQUIRE_FALSE(MoveFolders(Moves));
	CHECK(Folder.Read("New/A/Inner/file") == "a");
	CHECK(Folder.Read("New/A/Kept") == "theirs");
	CHECK(Folder.Read("A/Kept") == "mine");
	CHECK(Folder.Read("Blocked/B/file") == "b");
	CHECK_FALSE(fs::exists(Folder.Path / "B"));
	REQUIRE_FALSE(MoveFolders(std::span(Moves).last(1)));
}

TEST_CASE("A folder with a relative link stays where the link leads", "[Foundation]")
{
	const Testing::FTestFolder Folder("WeltallFolderLinks");
	Folder.Put("Synced/file", "synced");
	Folder.Put("Home/A/file", "a");
	std::error_code Error;
	fs::create_directory_symlink(fs::path("..") / ".." / "Synced", Folder.Path / "Home" / "A" / "Saves", Error);
	if (Error)
	{
		SUCCEED("Windows lets only some users make links");
		return;
	}
	const std::array<FFolderMove, 1> Moves{{{Folder.Path / "Home" / "A", Folder.Path / "Home" / "Shared" / "A"}}};
	REQUIRE(MoveFolders(Moves));
	CHECK(Folder.Read("Home/A/Saves/file") == "synced");
	CHECK(Folder.Read("Home/A/file") == "a");
	CHECK_FALSE(fs::exists(Folder.Path / "Home" / "Shared"));
}
