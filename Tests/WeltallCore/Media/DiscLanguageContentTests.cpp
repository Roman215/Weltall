#include "Media/DiscLanguage.h"
#include "Media/GameLibrary.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <vector>

using namespace Weltall;

// The language of a disc's text, by the words of its menus' help: the USA discs', the undub's and the translations', and
// the languages a library of them gives.

TEST_CASE("The USA discs' text and the undub's is English", "[Media][Content][Language]")
{
	REQUIRE_DISC(Usa, EDiscRelease::UsaDisc1);
	CHECK(LanguageOfText(*Usa) == EDiscLanguage::English);
	for (const EDiscRelease Release : {EDiscRelease::UsaDisc2, EDiscRelease::UndubDisc1, EDiscRelease::UndubDisc2})
	{
		if (const FIso9660* Disc = Testing::FindDisc(Release))
		{
			CHECK(LanguageOfText(*Disc) == EDiscLanguage::English);
		}
	}
}

TEST_CASE("The French translation's text is French", "[Media][Content][Language]")
{
	REQUIRE_PATCHED_DISC(Disc1, EDiscRelease::UsaDisc1);
	REQUIRE_PATCHED_DISC(Disc2, EDiscRelease::UsaDisc2);
	CHECK(LanguageOfText(*Disc1) == EDiscLanguage::French);
	CHECK(LanguageOfText(*Disc2) == EDiscLanguage::French);
}

TEST_CASE("The Italian translation's text is Italian", "[Media][Content][Language]")
{
	REQUIRE_ITALIAN_DISC(Disc1, EDiscRelease::UsaDisc1);
	REQUIRE_ITALIAN_DISC(Disc2, EDiscRelease::UsaDisc2);
	CHECK(LanguageOfText(*Disc1) == EDiscLanguage::Italian);
	CHECK(LanguageOfText(*Disc2) == EDiscLanguage::Italian);
}

TEST_CASE("The Brazilian translation's text is Portuguese", "[Media][Content][Language]")
{
	REQUIRE_BRAZILIAN_DISC(Disc, EDiscRelease::UsaDisc1);
	CHECK(LanguageOfText(*Disc) == EDiscLanguage::Portuguese);
}

TEST_CASE("The Russian translation's text is Russian", "[Media][Content][Language]")
{
	REQUIRE_RUSSIAN_DISC(Disc1, EDiscRelease::UsaDisc1);
	REQUIRE_RUSSIAN_DISC(Disc2, EDiscRelease::UsaDisc2);
	CHECK(LanguageOfText(*Disc1) == EDiscLanguage::Russian);
	CHECK(LanguageOfText(*Disc2) == EDiscLanguage::Russian);
}

TEST_CASE("The German translation's text is German", "[Media][Content][Language]")
{
	REQUIRE_GERMAN_DISC(Disc1, EDiscRelease::UsaDisc1);
	REQUIRE_GERMAN_DISC(Disc2, EDiscRelease::UsaDisc2);
	CHECK(LanguageOfText(*Disc1) == EDiscLanguage::German);
	CHECK(LanguageOfText(*Disc2) == EDiscLanguage::German);
}

TEST_CASE("A mod's patched disc is still English", "[Media][Content][Language]")
{
	REQUIRE_MODDED_DISC(Disc, EDiscRelease::UsaDisc1);
	CHECK(LanguageOfText(*Disc) == EDiscLanguage::English);
}

TEST_CASE("A library with a translation beside the originals plays the one its language asks for", "[Media][Content][Language]")
{
	REQUIRE_DISC(Usa, EDiscRelease::UsaDisc1);
	const std::optional<std::filesystem::path> Patched = Testing::PatchedGamesFolder();
	if (!Patched)
	{
		WARN("patched discs not found (WELTALL_PATCHED_GAMES)");
		return;
	}
	const std::array<std::filesystem::path, 2> Folders{std::filesystem::path(WELTALL_GAMES_DIR), *Patched};
	FGameLibrary Library = FGameLibrary::Scan(Folders);
	const std::vector<EDiscLanguage> Languages = Library.Languages();
	CHECK(std::is_sorted(Languages.begin(), Languages.end()));
	CHECK(std::find(Languages.begin(), Languages.end(), EDiscLanguage::English) != Languages.end());
	CHECK(std::find(Languages.begin(), Languages.end(), EDiscLanguage::French) != Languages.end());
	// The translation by itself, as it always did; each language's own discs once chosen.
	CHECK(Library.PlayedLanguage() == EDiscLanguage::French);
	for (const EDiscLanguage Language : Languages)
	{
		Library.SetLanguage(Language);
		CHECK(Library.PlayedLanguage() == Language);
		REQUIRE(Library.PlayableDisc(1) != nullptr);
		if (Language != EDiscLanguage::Japanese)
		{
			CHECK(LanguageOfText(*Library.PlayableDisc(1)) == Language);
		}
	}
	// One no disc is in leaves the choice to the discs.
	Library.SetLanguage(EDiscLanguage::Portuguese);
	CHECK(Library.PlayedLanguage() == EDiscLanguage::French);
}
