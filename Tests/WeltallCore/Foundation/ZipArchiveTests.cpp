#include "Foundation/LittleEndian.h"
#include "Foundation/ZipArchive.h"
#include "Support/ZipWriter.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <string_view>
#include <vector>

using namespace Weltall;
using namespace Weltall::Testing;

namespace
{
	std::vector<uint8> BytesOf(std::string_view Text)
	{
		return {Text.begin(), Text.end()};
	}

	TResult<std::shared_ptr<const FZipArchive>> OpenZip(std::vector<uint8> Bytes)
	{
		return FZipArchive::Open(std::make_shared<FMemoryByteSource>(std::move(Bytes)));
	}

	std::string TextOf(const FZipArchive& Archive, std::string_view Name)
	{
		const std::optional<std::size_t> Entry = Archive.Find(Name);
		const auto Bytes = Entry ? Archive.Read(*Entry, 1000) : std::nullopt;
		return Bytes ? std::string(Bytes->begin(), Bytes->end()) : "(none)";
	}

	// "aaaaaaaaaa", packed by zlib.
	const std::vector<uint8> TenAs{0x4B, 0x4C, 0x84, 0x01, 0x00};
}

TEST_CASE("A zip's files are read in place, stored or deflated, found by their paths", "[Foundation]")
{
	const std::vector<FZipped> Files{
		{"pack/one.txt", BytesOf("the first"), {}, 0},
		{"pack/", {}, {}, 0},
		{"pack\\inner\\two.txt", BytesOf("aaaaaaaaaa"), TenAs, 8},
		{"empty", {}, {}, 0},
		{"secret", BytesOf("kept back"), {}, 0, 1},
		{"strange", BytesOf("packed otherwise"), BytesOf("?"), 14},
	};
	for (const bool bLarge : {false, true})
	{
		INFO("written as a large archive: " << bLarge);
		const auto Archive = OpenZip(MakeZip(Files, bLarge, "PK, and a comment after it"));
		REQUIRE(Archive);
		const FZipArchive& Zip = **Archive;
		// Neither the folder nor the entries that cannot be read.
		REQUIRE(Zip.Num() == 3);
		CHECK(Zip.Name(0) == "pack/one.txt");
		CHECK(Zip.Size(0) == 9);
		CHECK(TextOf(Zip, "pack/one.txt") == "the first");
		CHECK(TextOf(Zip, "pack/inner/two.txt") == "aaaaaaaaaa");
		CHECK(TextOf(Zip, "empty").empty());
		CHECK_FALSE(Zip.Find("pack/One.txt"));
		CHECK_FALSE(Zip.Find("secret"));
		CHECK_FALSE(Zip.Read(0, 8));
	}
}

TEST_CASE("A zip of thousands of files finds each one, and a damaged one is told from a whole one", "[Foundation]")
{
	std::vector<FZipped> Files;
	for (int32 Number = 0; Number < 3000; ++Number)
	{
		Files.push_back({"folder/" + std::to_string(Number * 7919), BytesOf(std::to_string(Number)), {}, 0});
	}
	std::vector<uint8> Bytes = MakeZip(Files);
	const auto Whole = OpenZip(Bytes);
	REQUIRE(Whole);
	bool bAll = (*Whole)->Num() == Files.size();
	for (int32 Number = 0; Number < 3000; ++Number)
	{
		bAll = bAll && TextOf(**Whole, "folder/" + std::to_string(Number * 7919)) == std::to_string(Number);
	}
	CHECK(bAll);

	CHECK_FALSE(OpenZip({}));
	CHECK_FALSE(OpenZip(BytesOf("a text that is no archive, long enough to hold an end record")));
	CHECK_FALSE(OpenZip({Bytes.begin(), Bytes.end() - 30}));
	// A byte of the first file's changed: its checksum tells.
	std::vector<uint8> Changed = Bytes;
	Changed[30 + std::string_view("folder/0").size() + 6] ^= 1;
	const auto Damaged = OpenZip(Changed);
	REQUIRE(Damaged);
	CHECK(TextOf(**Damaged, "folder/0") == "(none)");
	CHECK(TextOf(**Damaged, "folder/7919") == "1");
}
