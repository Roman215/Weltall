#include "Media/GameMovies.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <utility>

using namespace Weltall;

namespace
{
	FGameFileIndex ReadIndex(const FIso9660& Disc)
	{
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		return *Index;
	}
}

TEST_CASE("Disc 1's movies are its movie group's files, the boot's logos movie 16 among them", "[Media][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const FGameFileIndex Index = ReadIndex(*Disc);
	const auto First = FindMovie(Index, 0);
	REQUIRE(First);
	CHECK(First->FirstLba == 41);
	CHECK(First->SectorCount == 784);
	const auto Desert = FindMovie(Index, 7);
	REQUIRE(Desert);
	CHECK(Desert->SectorCount == 10696);
	const auto Logos = FindMovie(Index, 16);
	REQUIRE(Logos);
	CHECK(Logos->SectorCount == 2456);
	CHECK_FALSE(FindMovie(Index, 17));
	CHECK_FALSE(FindMovie(Index, -1));
}

TEST_CASE("Disc 2 has twelve movies, its boot's logos movie 7, the file disc 1 boots with", "[Media][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc2);
	const FGameFileIndex Index = ReadIndex(*Disc);
	const auto Logos = FindMovie(Index, 7);
	REQUIRE(Logos);
	CHECK(Logos->SectorCount == 2456);
	CHECK(FindMovie(Index, 11));
	CHECK_FALSE(FindMovie(Index, 12));
	CHECK_FALSE(FindMovie(Index, 16));
}

TEST_CASE("A movie whose size a patcher overwrote with another file's runs to the next file", "[Media][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc2);
	auto Program = Disc->ReadFile("SLUS_006.69");
	REQUIRE(Program);
	const auto Whole = FindMovie(ReadIndex(*Disc), 11);
	REQUIRE(Whole);
	CHECK(Whole->SectorCount == 6576);
	// The boot program's own size, as a mod's patcher leaves the last movie's record on this disc.
	constexpr std::size_t RecordBytes = 7;
	const std::size_t SizeAt = FPsxExecutable::HeaderSize + (FGameFileIndex::IndexAddress - 0x80010000) + 12 * RecordBytes + 3;
	const std::size_t Size = Program->size();
	CHECK(Size == 303104);
	for (std::size_t Byte = 0; Byte < 4; ++Byte)
	{
		(*Program)[SizeAt + Byte] = static_cast<uint8>(Size >> (8 * Byte));
	}
	const auto Executable = FPsxExecutable::Parse(std::move(*Program));
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	CHECK(Index->Records()[12].Size == 303104);
	const auto Patched = FindMovie(*Index, 11);
	REQUIRE(Patched);
	CHECK(Patched->FirstLba == Whole->FirstLba);
	CHECK(Patched->SectorCount == Whole->SectorCount);
}
