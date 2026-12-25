#include "Host/PlayerFolders.h"
#include "Host/PortableProfile.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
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

	/** While one is there, Folder is the base of a user's folders, whatever this system's own user has set. */
	class FUserBase
	{
	public:
		explicit FUserBase(const Testing::FTestFolder& Folder) : Base(Folder.Path / "Base")
		{
#if !defined(_WIN32) && !defined(__APPLE__)
			for (std::size_t Index = 0; Index < Variables.size(); ++Index)
			{
				if (const char* Set = std::getenv(Variables[Index]))
				{
					Before[Index] = Set;
				}
				unsetenv(Variables[Index]);
			}
#endif
		}
		~FUserBase()
		{
#if !defined(_WIN32) && !defined(__APPLE__)
			for (std::size_t Index = 0; Index < Variables.size(); ++Index)
			{
				if (Before[Index])
				{
					setenv(Variables[Index], Before[Index]->c_str(), 1);
				}
			}
#endif
		}
		FUserBase(const FUserBase&) = delete;
		FUserBase& operator=(const FUserBase&) = delete;

		const fs::path Base;

#if !defined(_WIN32) && !defined(__APPLE__)
	private:
		static constexpr std::array<const char*, 2> Variables{"XDG_CONFIG_HOME", "XDG_DATA_HOME"};
		std::array<std::optional<std::string>, 2> Before;
#endif
	};

	/** Where the versions up to 1.1.0 kept the profile of the user at Base. */
	FPlayerProfile BeforeIn(const fs::path& Base)
	{
#if defined(_WIN32)
		return {Base / "Weltall", Base / "Weltall" / "Saves"};
#elif defined(__APPLE__)
		const fs::path Folder = Base / "Library" / "Application Support" / "Weltall";
		return {Folder, Folder / "Saves"};
#else
		return {Base / ".config" / "Weltall", Base / ".local" / "share" / "Weltall" / "Saves"};
#endif
	}

	void Write(const Testing::FTestFolder& Folder, const fs::path& Path, std::string_view Text)
	{
		Folder.Put(Path.lexically_relative(Folder.Path), Text);
	}

	std::string Read(const Testing::FTestFolder& Folder, const fs::path& Path)
	{
		return Folder.Read(Path.lexically_relative(Folder.Path));
	}

	/** A profile of version 1.1.0's with a setting, a log, a save and a save state. */
	FPlayerProfile PutBefore(const Testing::FTestFolder& Folder, const fs::path& Base)
	{
		const FPlayerProfile Before = BeforeIn(Base);
		Write(Folder, Before.SettingsFile(), "settings");
		Write(Folder, Before.Settings / "Saved" / "Logs" / "Weltall.log", "old log");
		Write(Folder, Before.Settings / "Saved" / "Logs" / "Older.log", "older log");
		Write(Folder, Before.Saves / "Card1" / "No01.sav", "first");
		Write(Folder, Before.States() / "Slot 1.state", "state");
		return Before;
	}
}

TEST_CASE("The player's folders lie where the system keeps programs' data", "[Host]")
{
	const FPlayerProfile Profile = UserProfile("base");
	CHECK(Profile.Settings.parent_path().filename() == "Romasters");
	CHECK(Profile.SettingsFile() == Profile.Settings / "Settings.txt");
	CHECK(Profile.States() == Profile.Saves.parent_path() / "States");
	CHECK(Profile.Saves.filename() == "Saves");
#if defined(_WIN32)
	CHECK(Profile.Settings == fs::path("base") / "Romasters" / "Weltall");
	CHECK(Profile.Saves == fs::path("base") / "Romasters" / "Weltall" / "Saves");
#elif defined(__APPLE__)
	CHECK(Profile.Settings == fs::path("base") / "Library" / "Application Support" / "Romasters" / "Weltall");
	CHECK(Profile.Saves == Profile.Settings / "Saves");
#else
	CHECK(Profile.Settings.filename() == "Weltall");
	CHECK(Profile.Saves.parent_path().filename() == "Weltall");
	CHECK(Profile.Saves.parent_path().parent_path().filename() == "Romasters");
#endif
	const Testing::FTestFolder Folder("WeltallPlayerFolders");
	fs::create_directories(Folder.Path / "mods");
	CHECK(fs::equivalent(ModsFolderBeside(Folder.Path / "Games"), Folder.Path / "mods"));
	CHECK(AssetsFolderBeside(Folder.Path / "Games") == Folder.Path / "Assets");
}

TEST_CASE("A program with a Portable folder keeps its profile there", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallPortableProgram");
	const FUserBase User(Folder);
	const FPlayerProfile Before = PutBefore(Folder, User.Base);
	const fs::path Program = Folder.Path / "Program";
	std::vector<std::string> Reported;
	const FReportLine Report = [&Reported](EReport, const std::string& Line) { Reported.push_back(Line); };

	// Its profile is copied from where an earlier version kept the user's, which stays there.
	fs::create_directories(Program / "Portable");
	const FPlayerProfile Portable = ProfileOfProgram(Program, User.Base, Report);
	CHECK(Portable.Settings == Program / "Portable");
	CHECK(Portable.Saves == Program / "Portable" / "Saves");
	CHECK(Portable.bPortable);
	CHECK(Folder.Read("Program/Portable/Settings.txt") == "settings");
	CHECK(Folder.Read("Program/Portable/Saves/Card1/No01.sav") == "first");
	CHECK(Read(Folder, Before.SettingsFile()) == "settings");
	CHECK(ProfileOfProgram(Program, User.Base, Report).Settings == Portable.Settings);
	CHECK(fs::exists(Before.Settings));
	CHECK(Reported.empty());

	// A folder that cannot take the profile leaves the user's own in use, reported.
	const fs::path Blocked = Folder.Path / "Blocked";
	Folder.Put("Blocked/Portable/Saves", "a file");
	const FPlayerProfile Instead = ProfileOfProgram(Blocked, User.Base, Report);
	CHECK(Instead.Saves == Before.Saves);
	CHECK_FALSE(Instead.bPortable);
	CHECK(Reported.size() == 1);

	// Without one, the program uses the user's own.
	fs::create_directories(Folder.Path / "Plain");
	const FPlayerProfile Own = ProfileOfProgram(Folder.Path / "Plain", User.Base, Report);
	CHECK(Own.Settings == UserProfile(User.Base).Settings);
	CHECK(Own.Settings != Before.Settings);
	CHECK(Read(Folder, Own.SettingsFile()) == "settings");
}

TEST_CASE("The profile of an earlier version moves whole into the folder the ports share, once", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallMovedProfile");
	const FUserBase User(Folder);
	const FPlayerProfile Before = PutBefore(Folder, User.Base);
	std::vector<std::string> Reported;
	const FReportLine Report = [&Reported](EReport, const std::string& Line) { Reported.push_back(Line); };

	// Looking does not move it.
	CHECK(UserProfile(User.Base).Settings == Before.Settings);
	CHECK(UserProfile(User.Base).Saves == Before.Saves);
	const FPlayerProfile Moved = MovedUserProfile(User.Base, Report);
	CHECK(Moved.Settings.parent_path().filename() == "Romasters");
	CHECK(Read(Folder, Moved.SettingsFile()) == "settings");
	CHECK(Read(Folder, Moved.Settings / "Saved" / "Logs" / "Weltall.log") == "old log");
	CHECK(Read(Folder, Moved.Saves / "Card1" / "No01.sav") == "first");
	CHECK(Read(Folder, Moved.States() / "Slot 1.state") == "state");
	CHECK_FALSE(fs::exists(Before.Settings));
	CHECK_FALSE(fs::exists(Before.Saves.parent_path()));
	CHECK(Reported.size() == 1);

	// An earlier version started again makes a folder of its own: the one in use stays as it is.
	Write(Folder, Before.SettingsFile(), "defaults");
	Write(Folder, Before.Saves / "Card1" / "No01.sav", "another");
	CHECK(MovedUserProfile(User.Base, Report).Settings == Moved.Settings);
	CHECK(Read(Folder, Moved.SettingsFile()) == "settings");
	CHECK(Read(Folder, Moved.Saves / "Card1" / "No01.sav") == "first");
	CHECK(Read(Folder, Before.Saves / "Card1" / "No01.sav") == "another");
	CHECK(Reported.size() == 1);
}

TEST_CASE("A moved profile joins the files the engine has put in the shared folder, and replaces none", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallJoinedProfile");
	const FUserBase User(Folder);
	const fs::path Shared = UserProfile(User.Base).Settings;
	const FPlayerProfile Before = PutBefore(Folder, User.Base);
	Write(Folder, Shared / "Saved" / "Logs" / "Weltall.log", "new log");

	const FPlayerProfile Moved = MovedUserProfile(User.Base, nullptr);
	CHECK(Moved.Settings == Shared);
	CHECK(Read(Folder, Moved.SettingsFile()) == "settings");
	CHECK(Read(Folder, Moved.Saves / "Card1" / "No01.sav") == "first");
	CHECK(Read(Folder, Shared / "Saved" / "Logs" / "Weltall.log") == "new log");
	CHECK(Read(Folder, Shared / "Saved" / "Logs" / "Older.log") == "older log");
	CHECK(Read(Folder, Before.Settings / "Saved" / "Logs" / "Weltall.log") == "old log");
	CHECK_FALSE(fs::exists(Before.SettingsFile()));
	CHECK(UserProfile(User.Base).Settings == Shared);
}

TEST_CASE("A profile that cannot move stays whole and in use where it is", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallUnmovedProfile");
	const FUserBase User(Folder);
	const fs::path Shared = UserProfile(User.Base).Settings.parent_path();
	const FPlayerProfile Before = PutBefore(Folder, User.Base);
	Write(Folder, Shared, "a file in the shared folder's place");
	std::vector<std::string> Reported;

	const FPlayerProfile Used = MovedUserProfile(User.Base, [&Reported](EReport, const std::string& Line) { Reported.push_back(Line); });
	CHECK(Used.Settings == Before.Settings);
	CHECK(Used.Saves == Before.Saves);
	CHECK(Read(Folder, Before.SettingsFile()) == "settings");
	CHECK(Read(Folder, Before.Saves / "Card1" / "No01.sav") == "first");
	CHECK(Read(Folder, Shared) == "a file in the shared folder's place");
	REQUIRE(Reported.size() == 1);
	CHECK(Reported.front().find("stay where they are") != std::string::npos);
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

TEST_CASE("A failed import into a portable profile leaves no copies to win over what is played after it", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallPortableStale");
	const FPlayerProfile User = UserIn(Folder);
	const fs::path Portable = Folder.Path / "Portable";
	Folder.Put("Portable/Saves/Card2/No07.sav", "portable");
	// Its save states come last, after the settings and the saves.
	Folder.Put("Portable/States", "a file");

	CHECK(ImportPortableProfile(Portable, User.SettingsFile(), User.Saves));
	CHECK(Folder.Read("Portable/Settings.txt") == "(none)");
	CHECK(Folder.Read("Portable/Saves/Card1/No01.sav") == "(none)");
	CHECK(Folder.Read("Portable/Saves/Card2/No07.sav") == "portable");
	CHECK(Folder.Read("Portable/States") == "a file");
	CHECK_FALSE(fs::exists(Portable / ".profile-import"));

	Folder.Put("Config/Settings.txt", "changed since");
	Folder.Put("Data/Saves/Card1/No01.sav", "played on");
	fs::remove(Portable / "States");
	REQUIRE_FALSE(ImportPortableProfile(Portable, User.SettingsFile(), User.Saves));
	CHECK(Folder.Read("Portable/Settings.txt") == "changed since");
	CHECK(Folder.Read("Portable/Saves/Card1/No01.sav") == "played on");
	CHECK(Folder.Read("Portable/Saves/Card2/No07.sav") == "portable");
	CHECK(Folder.Read("Portable/States/Slot 1.state") == "state");
	CHECK_FALSE(fs::exists(Portable / ".profile-import"));
}

TEST_CASE("An import into a portable profile that was cut off is made again from the profile as it is", "[Host]")
{
	const Testing::FTestFolder Folder("WeltallPortableCutOff");
	const FPlayerProfile User = UserIn(Folder);
	const fs::path Portable = Folder.Path / "Portable";
	Folder.Put("Portable/.profile-import/Files/Saves/Card1/No01.sav", "older");
	Folder.Put("Portable/.profile-import/Files/Saves/Card1/No09.sav", "deleted since");

	REQUIRE_FALSE(ImportPortableProfile(Portable, User.SettingsFile(), User.Saves));
	CHECK(Folder.Read("Portable/Saves/Card1/No01.sav") == "first");
	CHECK(Folder.Read("Portable/Saves/Card1/No09.sav") == "(none)");
	CHECK(fs::is_regular_file(Portable / ".profile-imported"));
	CHECK_FALSE(fs::exists(Portable / ".profile-import"));
}
