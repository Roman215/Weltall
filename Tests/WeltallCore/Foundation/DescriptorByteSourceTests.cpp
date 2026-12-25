#include "Foundation/DescriptorByteSource.h"

#include <catch_amalgamated.hpp>

#if !defined(_WIN32)
#include <array>
#include <cstdlib>
#include <string>
#include <unistd.h>

using namespace Weltall;

TEST_CASE("A file known by its descriptor alone is read at any place, a pipe refused", "[Foundation]")
{
	std::string Name = "/tmp/weltall-descriptor-XXXXXX";
	const int File = ::mkstemp(Name.data());
	REQUIRE(File >= 0);
	::unlink(Name.c_str());
	REQUIRE(::write(File, "0123456789", 10) == 10);
	const auto Source = FDescriptorByteSource::Take(File);
	REQUIRE(Source);
	CHECK((*Source)->Size() == 10);
	std::array<uint8, 4> Bytes{};
	REQUIRE((*Source)->Read(6, Bytes));
	CHECK(std::string(Bytes.begin(), Bytes.end()) == "6789");
	REQUIRE((*Source)->Read(0, Bytes));
	CHECK(std::string(Bytes.begin(), Bytes.end()) == "0123");
	CHECK_FALSE((*Source)->Read(7, Bytes));
	CHECK_FALSE((*Source)->Read(~uint64{0}, Bytes));

	std::array<int, 2> Pipe{};
	REQUIRE(::pipe(Pipe.data()) == 0);
	CHECK_FALSE(FDescriptorByteSource::Take(Pipe[0]));
	::close(Pipe[1]);
	CHECK_FALSE(FDescriptorByteSource::Take(-1));
}
#endif
