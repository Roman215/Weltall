#include "Textures/TexturePackChoices.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Weltall;

TEST_CASE("A file's pack is the folder or zip at the top of the textures folder", "[textures]")
{
	CHECK(TexturePackOf("Perfect ART Works-texture-replacements/abc.png") == "Perfect ART Works-texture-replacements");
	CHECK(TexturePackOf("XenogearsHD_pack.zip/xhd_frames/index.txt") == "XenogearsHD_pack");
	CHECK(TexturePackOf("Pack.ZIP/a.png") == "Pack");
	CHECK(TexturePackOf("village/door-0123456789abcdef.png") == "village");
	CHECK(TexturePackOf("0123456789abcdef.png").empty());
	CHECK(TexturePackOf(".zip/a.png") == ".zip");
}

TEST_CASE("Pack names are kept on one line, separated by bars", "[textures]")
{
	const std::vector<std::string> Names = ReadPackNames(" XenogearsHD_pack |Perfect ART Works-texture-replacements|| ");
	CHECK(Names == std::vector<std::string>{"XenogearsHD_pack", "Perfect ART Works-texture-replacements"});
	CHECK(WritePackNames(Names) == "XenogearsHD_pack | Perfect ART Works-texture-replacements");
	CHECK(ReadPackNames("").empty());
	CHECK(HasPackName(Names, "xenogearshd_PACK"));
	CHECK_FALSE(HasPackName(Names, "Xenogears"));
}
