#include "Foundation/FileByteSource.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <fstream>
#include <thread>
#include <vector>

using namespace Weltall;

TEST_CASE("A file is read at many places at once, each read its own bytes", "[Foundation]")
{
	const Testing::FTestFolder Folder("WeltallFileByteSource");
	const std::filesystem::path Path = Folder.Path / "numbers.bin";
	constexpr std::size_t Size = 1 << 20;
	const auto ByteAt = [](std::size_t Offset) { return static_cast<uint8>(Offset * 31 + (Offset >> 8) * 7); };
	{
		std::vector<char> Bytes(Size);
		for (std::size_t Offset = 0; Offset < Size; ++Offset)
		{
			Bytes[Offset] = static_cast<char>(ByteAt(Offset));
		}
		std::ofstream(Path, std::ios::binary).write(Bytes.data(), static_cast<std::streamsize>(Size));
	}
	const auto Source = FFileByteSource::Open(Path);
	REQUIRE(Source);
	CHECK((*Source)->Size() == Size);

	std::atomic<int32> Wrong = 0;
	std::vector<std::thread> Readers;
	for (std::size_t Reader = 0; Reader < 8; ++Reader)
	{
		Readers.emplace_back([&, Reader]()
		{
			// One in two reads much, the others little, as a texture pack's arenas and characters.
			std::vector<uint8> Bytes(Reader % 2 == 0 ? Size / 2 : 64);
			for (std::size_t Turn = 0; Turn < 200; ++Turn)
			{
				const std::size_t From = (Reader * 7919 + Turn * 104729) % (Size - Bytes.size());
				bool bRight = (*Source)->Read(From, Bytes);
				for (std::size_t At = 0; bRight && At < Bytes.size(); At += 61)
				{
					bRight = Bytes[At] == ByteAt(From + At);
				}
				Wrong += bRight ? 0 : 1;
			}
		});
	}
	for (std::thread& Reader : Readers)
	{
		Reader.join();
	}
	CHECK(Wrong == 0);

	std::array<uint8, 4> Bytes{};
	CHECK((*Source)->Read(Size - 4, Bytes));
	CHECK_FALSE((*Source)->Read(Size - 3, Bytes));
	CHECK_FALSE((*Source)->Read(~uint64{0}, Bytes));
	CHECK_FALSE(FFileByteSource::Open(Folder.Path / "none.bin"));
}
