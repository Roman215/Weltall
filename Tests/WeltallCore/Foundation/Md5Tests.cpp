#include "Foundation/Md5.h"

#include <catch_amalgamated.hpp>

#include <string_view>

using namespace Weltall;

TEST_CASE("MD5 gives the digests of its specification", "[Foundation]")
{
	const auto Digest = [](std::string_view Text) { return Md5Hex({reinterpret_cast<const uint8*>(Text.data()), Text.size()}); };
	CHECK(Digest("") == "d41d8cd98f00b204e9800998ecf8427e");
	CHECK(Digest("abc") == "900150983cd24fb0d6963f7d28e17f72");
	CHECK(Digest("abcdefghijklmnopqrstuvwxyz") == "c3fcd3d76192e4007dfb496cca67e13b");
	// 62 characters leave the length no room in their block, 80 make two.
	CHECK(Digest("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") == "d174ab98d277d9f5a5611c2c9f419d9f");
	CHECK(Digest("12345678901234567890123456789012345678901234567890123456789012345678901234567890") == "57edf4a22be3c955ac49da2e2107b67a");
}
