#include "Foundation/PathText.h"
#include "Foundation/WrittenText.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	std::string Written(std::vector<uint8> Bytes)
	{
		return WrittenText(Bytes);
	}
}

TEST_CASE("A file's text is read however an editor wrote it", "[Foundation]")
{
	CHECK(Written({'a', 'b'}) == "ab");
	CHECK(Written({}).empty());
	CHECK(Written({0xEF, 0xBB, 0xBF, 'a', 0xC3, 0xA9}) == "a\xC3\xA9");
	// UTF-16 either way round: a letter, one of two bytes, one of three and one past the first plane.
	CHECK(Written({0xFF, 0xFE, 'a', 0, 0xE9, 0, 0x27, 0x59, 0x3D, 0xD8, 0x00, 0xDE}) == "a\xC3\xA9\xE5\xA4\xA7\xF0\x9F\x98\x80");
	CHECK(Written({0xFE, 0xFF, 0, 'a', 0, 0xE9, 0x59, 0x27, 0xD8, 0x3D, 0xDE, 0x00}) == "a\xC3\xA9\xE5\xA4\xA7\xF0\x9F\x98\x80");
	// Half a pair stands as a character that cannot be read, and the text goes on.
	CHECK(Written({0xFF, 0xFE, 0x3D, 0xD8, 'b', 0}) == "\xEF\xBF\xBD" "b");
}

TEST_CASE("A path is told in UTF-8 and named in it, or in the system's own characters", "[Foundation]")
{
	const std::filesystem::path Path = u8"\u5927\u5730-\u0416.wav";
	const std::string Text = "\xE5\xA4\xA7\xE5\x9C\xB0-\xD0\x96.wav";
	CHECK(PathText(Path) == Text);
	CHECK(TextPath(Text) == Path);
	CHECK(NamedPath(Text) == Path);
	CHECK(NamedPath("Game (Disc 1).bin") == std::filesystem::path("Game (Disc 1).bin"));
	// Not UTF-8: whatever the system reads in it, it is a name with the same end, and the game goes on.
	CHECK(NamedPath("Jeu \xE9t\xE9.bin").extension() == ".bin");
	CHECK_FALSE(NamedPath("\x81").empty());
}
