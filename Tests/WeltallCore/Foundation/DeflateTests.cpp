#include "Chd/ChdInflate.h"
#include "Foundation/Deflate.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <random>
#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	/** How many bytes it packs to; it must unpack to itself. */
	std::size_t PackedSize(const std::vector<uint8>& Bytes)
	{
		const std::vector<uint8> Packed = Deflate(Bytes);
		std::vector<uint8> Unpacked(Bytes.size());
		REQUIRE(Chd::FInflater().Inflate(Packed, Unpacked));
		REQUIRE(Unpacked == Bytes);
		return Packed.size();
	}
}

TEST_CASE("What Deflate packs unpacks to itself, smaller where it repeats", "[Foundation]")
{
	CHECK(PackedSize({}) < 8);
	CHECK(PackedSize({7}) < 8);
	CHECK(PackedSize({7, 7}) < 8);
	// One byte over and over: runs of the longest match, each overlapping what it writes.
	CHECK(PackedSize(std::vector<uint8>(100000, 9)) < 300);

	std::mt19937 Random(3);
	std::vector<uint8> Noise(200000);
	for (uint8& Byte : Noise)
	{
		Byte = static_cast<uint8>(Random());
	}
	// What cannot be packed is stored, a few bytes to each 65,535.
	CHECK(PackedSize(Noise) < Noise.size() + 64);

	// The same again farther back than a match reaches, and just within it.
	for (const std::size_t Between : {32767u, 32768u, 40000u})
	{
		std::vector<uint8> Twice(Noise.begin(), Noise.begin() + static_cast<std::ptrdiff_t>(Between));
		Twice.insert(Twice.end(), Noise.begin(), Noise.begin() + 1000);
		const std::size_t Packed = PackedSize(Twice);
		CHECK((Packed < Between + 200) == (Between < 32768));
	}

	std::string Words;
	for (int32 Line = 0; Line < 4000; ++Line)
	{
		Words += "line " + std::to_string(Line * 7919 % 1000) + " of the text, " + (Line % 3 == 0 ? "short\n" : "somewhat longer than the others\n");
	}
	CHECK(PackedSize({Words.begin(), Words.end()}) < Words.size() / 5);

	// Counts that grow like Fibonacci's would give the rarest bytes codes longer than Deflate has.
	std::vector<uint8> Steep;
	std::size_t Count = 1;
	std::size_t Before = 1;
	for (uint8 Symbol = 0; Symbol < 24; ++Symbol)
	{
		for (std::size_t Each = 0; Each < Count; ++Each)
		{
			Steep.push_back(Symbol);
		}
		Before += Count;
		std::swap(Before, Count);
	}
	std::shuffle(Steep.begin(), Steep.end(), Random);
	PackedSize(Steep);
}
