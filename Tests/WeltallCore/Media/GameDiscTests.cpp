#include "Media/GameFileIndex.h"
#include "Media/MovieSubtitles.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <tuple>
#include <utility>
#include <vector>

using namespace Weltall;

namespace
{
	void CheckBootFiles(const FIso9660& Disc, const char* Serial)
	{
		// Everything else on the disc is reached through the game's own file index.
		REQUIRE(Disc.Entries().size() == 2);
		CHECK(Disc.Find("SYSTEM.CNF") != nullptr);
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		CHECK(*FindBootExecutable(Disc) == Serial);
		CHECK(Executable->LoadAddress() == 0x80010000);
		CHECK(Executable->InitialPc() == 0x80019524);
		CHECK(Executable->Body().size() == 0x49800);
	}
}

TEST_CASE("Disc 1 is identified and holds only its boot files", "[Media][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Identity = IdentifyDisc(*Disc);
	REQUIRE(Identity);
	CHECK(Identity->DiscNumber == 1);
	CheckBootFiles(*Disc, "SLUS_006.64");
}

TEST_CASE("Disc 2 is identified and holds only its boot files", "[Media][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc2);
	const auto Identity = IdentifyDisc(*Disc);
	REQUIRE(Identity);
	CHECK(Identity->DiscNumber == 2);
	CheckBootFiles(*Disc, "SLUS_006.69");
}

TEST_CASE("A disc whose program differs only where a patch of the game's data rewrites it is the release, patched", "[Media][Content]")
{
	for (const auto& [Release, Name] : {std::pair{EDiscRelease::UsaDisc1, "SLUS_006.64"}, std::pair{EDiscRelease::UsaDisc2, "SLUS_006.69"}})
	{
		REQUIRE_DISC(Disc, Release);
		const auto Program = Disc->ReadFile(Name);
		REQUIRE(Program);
		const auto At = [](uint32 Address) { return FPsxExecutable::HeaderSize + (Address - 0x80010000); };
		const auto Original = IdentifyExecutable(Name, *Program);
		REQUIRE(Original);
		CHECK(Original->Release == Release);
		CHECK_FALSE(Original->bPatched);
		// A translation moves and resizes files (their index records) and redraws the boot notice's picture.
		std::vector<uint8> Translated = *Program;
		Translated[At(0x80011000)] ^= 0xFF;
		Translated[At(0x80018003)] ^= 0xFF;
		Translated[At(0x8004EABC)] ^= 0xFF;
		Translated.back() ^= 0xFF;
		const auto Patched = IdentifyExecutable(Name, Translated);
		REQUIRE(Patched);
		CHECK(Patched->Release == Release);
		CHECK(Patched->DiscNumber == Original->DiscNumber);
		CHECK(Patched->bPatched);
		// So does code of the original's that Weltall does not run: the text's speed, and where a number's characters start.
		std::vector<uint8> Faster = Translated;
		Faster[At(0x80034964)] ^= 0xFF;
		Faster[At(0x80034967)] ^= 0xFF;
		Faster[At(0x80033B10)] ^= 0xFF;
		CHECK(IdentifyExecutable(Name, Faster));
		// Its other code changed, or the directory table after the index, it is a release Weltall does not know.
		std::vector<uint8> Coded = Translated;
		Coded[At(0x80019524)] ^= 0x01;
		CHECK_FALSE(IdentifyExecutable(Name, Coded));
		std::vector<uint8> Directories = Translated;
		Directories[At(0x80018004)] ^= 0xFF;
		CHECK_FALSE(IdentifyExecutable(Name, Directories));
		CHECK_FALSE(IdentifyExecutable(Release == EDiscRelease::UsaDisc1 ? "SLUS_006.69" : "SLUS_006.64", Translated));
	}
}

TEST_CASE("A disc patched on the undub's program is the USA release, patched, with the subtitles its program carries", "[Media][Content]")
{
	for (const auto& [Release, Played, Name] : {std::tuple{EDiscRelease::UndubDisc1, EDiscRelease::UsaDisc1, "SLUS_006.64"},
			 std::tuple{EDiscRelease::UndubDisc2, EDiscRelease::UsaDisc2, "SLUS_006.69"}})
	{
		REQUIRE_DISC(Disc, Release);
		const auto Program = Disc->ReadFile(Name);
		REQUIRE(Program);
		CHECK(IdentifyExecutable(Name, *Program)->Release == Release);
		// A mod's patcher moves the game's files: another index, the undub's code in its spare slots.
		std::vector<uint8> Modded = *Program;
		Modded[FPsxExecutable::HeaderSize + (0x80012000 - 0x80010000)] ^= 0xFF;
		const auto Identity = IdentifyExecutable(Name, Modded);
		REQUIRE(Identity);
		CHECK(Identity->Release == Played);
		CHECK(Identity->bPatched);
		CHECK_FALSE(Identity->bJapaneseCommands);
		const auto Read = [](std::vector<uint8> Bytes) {
			const auto Executable = FPsxExecutable::Parse(std::move(Bytes));
			REQUIRE(Executable);
			auto Index = FGameFileIndex::Read(*Executable);
			REQUIRE(Index);
			return std::move(*Index);
		};
		const FGameFileIndex Index = Read(Modded);
		CHECK_FALSE(Index.MovieSubtitles().Entries().empty());
		CHECK(Index.MovieSubtitles().Entries().size() == Read(*Program).MovieSubtitles().Entries().size());
		for (std::size_t Record = 280; Record <= 376; ++Record)
		{
			CHECK_FALSE(Index.Records()[Record].IsFile());
		}
		CHECK_FALSE(Index.TranslationFilesStart());
	}
}

TEST_CASE("A mod's patched discs play as the USA release, patched, with their own commands, subtitles and files", "[Media][Content]")
{
	for (const auto& [Release, Subtitled] : {std::pair{EDiscRelease::UsaDisc1, std::size_t{8}}, std::pair{EDiscRelease::UsaDisc2, std::size_t{3}}})
	{
		REQUIRE_MODDED_DISC(Disc, Release);
		INFO(DiscReleaseId(Release));
		const auto Identity = IdentifyDisc(*Disc);
		REQUIRE(Identity);
		CHECK(Identity->Release == Release);
		CHECK(Identity->bPatched);
		CHECK(Identity->bJapaneseCommands);
		const auto Executable = ReadBootExecutable(*Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		const std::vector<FMovieSubtitleEntry>& Movies = Index->MovieSubtitles().Entries();
		CHECK(Movies.size() == Subtitled);
		for (const FMovieSubtitleEntry& Movie : Movies)
		{
			INFO("movie " << Movie.Movie);
			CHECK(FMovieSubtitles::Load(Disc->Image(), *Index, Movie));
		}
	}
}
