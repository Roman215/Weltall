#include "Sound/MusicReplacements.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

TEST_CASE("Recordings are found by their keys whatever characters their names have", "[Sound]")
{
	const Testing::FTestFolder Folder("WeltallMusicNames");
	// No system's own code page has all of these.
	const std::filesystem::path Album = u8"\u30BC\u30CE\u30AE\u30A2\u30B9";
	Folder.Put(Album / u8"\u5927\u5730-\u00E9-\u0416-0123456789abcdef.wav", "x");
	Folder.Put(Album / u8"\u5927\u5730.\u97F3", "x");

	const auto Music = FMusicReplacements::Find(Folder.Path);
	REQUIRE(Music);
	CHECK((*Music)->Count() == 1);
	const auto Read = (*Music)->Read(0x0123456789ABCDEFull);
	REQUIRE(Read);
	REQUIRE(*Read);
	CHECK((*Read)->size() == 1);
}
