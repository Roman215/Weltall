#include "Host/PlayerFolders.h"
#include "Host/PortableProfile.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	namespace fs = std::filesystem;

	/** A profile in Folder with a setting, saves, an exported card and a quick save, and one save still being written. */
	FPlayerProfile UserIn(const Testing::FTestFolder& Folder)
	{
		Folder.Put("Config/Settings.txt", "settings");
		Folder.Put("Data/Saves/Card1/No01.sav", "first");
		Folder.Put("Data/Saves/Cards/Export.mcr", "card");
		Folder.Put("Data/Saves/LastSaved.txt", "last");
		Folder.Put("Data/Saves/Card1/No02.sav.new", "unfinished");
		Folder.Put("Data/States/Slot 1.state", "state");
		return {Folder.Path / "Config", Folder.Path / "Data" / "Saves"};
	}
}

TEST_CASE("The player's folders lie where the system keeps programs' data", "[Host]")
{
	const FPlayerProfile Profile = UserProfile("base");
	CHECK(Profile.SettingsFile() == Profile.Settings / "Settings.txt");
	CHECK(Profile.States() == Profile.Saves.parent_path() / "States");
	CHECK(Profile.Saves.filename() == "Saves");
#if defined(_WIN32)
	CHECK(Profile.Settings == fs::path("base") / "Weltall");
	CHECK(Profile.Saves == fs::path("base") / "Weltall" / "Saves");
#elif defined(__APPLE__)
	CHECK(Profile.Settings == fs::path("base") / "Library" / "Application Support" / "Weltall");
	CHECK(Profile.Saves == Profile.Settings / "Saves");
#else
	CHECK(Profile.Settings.filename() == "Weltall");
	CHECK(Profile.Saves.parent_path().filename() == "Weltall");
#endif
	const Testing::FTestFolder Folder("WeltallPlayerFolders");
	fs::create_directories(Folder.Path / "mods");
	CHECK(fs::equivalent(ModsFolderBeside(Folder.Path / "Games"), Folder.Path / "mods"));
	CHECK(AssetsFolderBeside(Folder.Path / "Games") == Folder.Path / "Assets");
}

TEST_CASE("A program with a Portable folder keeps its profile there", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallPortableProgram");
	const FPlayerProfile User = UserIn(Folder);
	const fs::path Program = Folder.Path / "Program";
	std::vector<std::string> Reported;
	const FReportLine Report = [&Reported](EReport, const std::string& Line) { Reported.push_back(Line); };

	fs::create_directories(Program);
	CHECK(ProfileOfProgram(Program, User, Report).Settings == User.Settings);
	fs::create_directories(Program / "Portable");
	const FPlayerProfile Portable = ProfileOfProgram(Program, User, Report);
	CHECK(Portable.Settings == Program / "Portable");
	CHECK(Portable.Saves == Program / "Portable" / "Saves");
	CHECK(Folder.Read("Program/Portable/Settings.txt") == "settings");
	CHECK(Reported.empty());

	// A folder that cannot take the profile leaves the user's own in use, reported.
	const fs::path Blocked = Folder.Path / "Blocked";
	Folder.Put("Blocked/Portable/Saves", "a file");
	CHECK(ProfileOfProgram(Blocked, User, Report).Saves == User.Saves);
	CHECK(Reported.size() == 1);
}

TEST_CASE("A portable profile takes the user's files once and keeps its own", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallPortableProfile");
	const FPlayerProfile User = UserIn(Folder);
	const fs::path Portable = Folder.Path / "Portable";
	Folder.Put("Portable/Saves/Card1/No01.sav", "portable");

	REQUIRE_FALSE(ImportPortableProfile(Portable, User.SettingsFile(), User.Saves));
	CHECK(Folder.Read("Portable/Settings.txt") == "settings");
	CHECK(Folder.Read("Portable/Saves/Card1/No01.sav") == "portable");
	CHECK(Folder.Read("Data/Saves/Card1/No01.sav") == "first");
	CHECK(Folder.Read("Portable/Saves/Cards/Export.mcr") == "card");
	CHECK(Folder.Read("Portable/Saves/LastSaved.txt") == "last");
	CHECK(Folder.Read("Portable/States/Slot 1.state") == "state");
	CHECK(Folder.Read("Portable/Saves/Card1/No02.sav.new") == "(none)");
	fs::remove(Portable / "States" / "Slot 1.state");
	REQUIRE_FALSE(ImportPortableProfile(Portable, User.SettingsFile(), User.Saves));
	CHECK(Folder.Read("Portable/States/Slot 1.state") == "(none)");
}

TEST_CASE("A portable profile whose import failed is taken at the next start", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallPortableRetry");
	const FPlayerProfile User = UserIn(Folder);
	const fs::path Portable = Folder.Path / "Portable";
	Folder.Put("Portable/Saves", "a file");

	CHECK(ImportPortableProfile(Portable, User.SettingsFile(), User.Saves));
	CHECK_FALSE(fs::exists(Portable / ".profile-imported"));
	CHECK(Folder.Read("Data/Saves/Card1/No01.sav") == "first");
	fs::remove(Portable / "Saves");
	REQUIRE_FALSE(ImportPortableProfile(Portable, User.SettingsFile(), User.Saves));
	CHECK(Folder.Read("Portable/Saves/Card1/No01.sav") == "first");
}
