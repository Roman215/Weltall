#include "WorldMap/WorldMapGroundPictures.h"

#include <catch_amalgamated.hpp>

#include <string>

using namespace Weltall;

namespace
{
	const std::string Still(64, '0');
}

TEST_CASE("A ground's cells are drawn from their block's picture, but the moving ones", "[WorldMap]")
{
	// The second block's cells: the west half of the second row from the north moves, and the last cell of the last row.
	std::string Moving = Still;
	Moving.replace(4, 4, "00ff");
	Moving.replace(60, 4, "8000");
	const auto Read = FWorldMapGroundPictures::Read("# a comment\n0 0 a/one.png " + Still + " key\n0 1 b/two.png " + Moving + "\r\n1 0 - " + Still + "\n1 1 a/one.png " + Still,
		2, 2, 100);
	REQUIRE(Read);
	REQUIRE(Read->Files().size() == 3);
	CHECK(Read->Files()[1] == "b/two.png");
	CHECK(Read->FileOf(0, 15, 15) == 100);
	CHECK(Read->FileOf(1, 0, 0) == 101);
	CHECK(Read->FileOf(1, 0, 1) == FWorldMapGroundPictures::NoFile);
	CHECK(Read->FileOf(1, 7, 1) == FWorldMapGroundPictures::NoFile);
	CHECK(Read->FileOf(1, 8, 1) == 101);
	CHECK(Read->FileOf(1, 14, 15) == 101);
	CHECK(Read->FileOf(1, 15, 15) == FWorldMapGroundPictures::NoFile);
	CHECK(Read->FileOf(2, 0, 0) == FWorldMapGroundPictures::NoFile);
	CHECK(Read->FileOf(3, 0, 0) == 102);
}

TEST_CASE("A ground's index names what is wrong with it", "[WorldMap]")
{
	for (const std::string& Line : {"0 1 a.png " + Still, "1 0 a.png " + Still, std::string("0 0 a.png 00"), "0 0 a.png g" + Still.substr(1), "0 x a.png " + Still})
	{
		CAPTURE(Line);
		const auto Read = FWorldMapGroundPictures::Read("# first\n" + Line, 1, 1);
		REQUIRE_FALSE(Read);
		CHECK(Read.Error().Message.find("line 2") != std::string::npos);
	}
	const std::string Block = "0 0 a.png " + Still + "\n";
	CHECK_FALSE(FWorldMapGroundPictures::Read(Block + Block, 1, 1));
	const auto Short = FWorldMapGroundPictures::Read(Block, 2, 1);
	REQUIRE_FALSE(Short);
	CHECK(Short.Error().Message == "block 1 of the ground is not listed");
}
