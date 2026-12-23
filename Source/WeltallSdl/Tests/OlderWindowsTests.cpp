#include <SDL3/SDL_platform_defines.h>
#include <catch_amalgamated.hpp>

#if defined(SDL_PLATFORM_WINDOWS)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

namespace
{
	/** The functions this program asks the system's libraries for as it starts, without which it does not. */
	std::set<std::string> AskedFor()
	{
		std::set<std::string> Names;
		const std::byte* const Program = reinterpret_cast<const std::byte*>(GetModuleHandleW(nullptr));
		const auto* Header = reinterpret_cast<const IMAGE_NT_HEADERS*>(Program + reinterpret_cast<const IMAGE_DOS_HEADER*>(Program)->e_lfanew);
		const DWORD Imports = Header->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
		for (const auto* Library = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(Program + Imports); Library->Name != 0; ++Library)
		{
			for (const auto* Import = reinterpret_cast<const IMAGE_THUNK_DATA*>(Program + Library->OriginalFirstThunk); Import->u1.AddressOfData != 0; ++Import)
			{
				if (!IMAGE_SNAP_BY_ORDINAL(Import->u1.Ordinal))
				{
					Names.insert(reinterpret_cast<const char*>(Program + Import->u1.AddressOfData + offsetof(IMAGE_IMPORT_BY_NAME, Name)));
				}
			}
		}
		return Names;
	}
}

TEST_CASE("The program asks for nothing that Windows 7 is without", "[OlderWindows]")
{
	const std::set<std::string> Names = AskedFor();
	CHECK(Names.contains("CreateFileW"));
	for (const char* Newer : {"CreateFile2", "CopyFile2", "GetSystemTimePreciseAsFileTime", "WaitOnAddress", "WakeByAddressAll", "WakeByAddressSingle",
			 "GetTempPath2W", "SetThreadDescription", "GetCurrentThreadStackLimits", "GetOverlappedResultEx", "GetDpiForWindow", "PathCchCanonicalizeEx"})
	{
		INFO(Newer);
		CHECK_FALSE(Names.contains(Newer));
	}
}

TEST_CASE("The standard library's files and clock work through what stands in for those", "[OlderWindows]")
{
	const std::filesystem::path Folder = std::filesystem::temp_directory_path() / "WeltallSdlOlderWindows";
	std::filesystem::remove_all(Folder);
	REQUIRE(std::filesystem::create_directories(Folder));
	std::ofstream(Folder / "from.txt") << "text";
	CHECK(std::filesystem::copy_file(Folder / "from.txt", Folder / "to.txt"));
	CHECK(std::filesystem::file_size(Folder / "to.txt") == 4);
	std::error_code Error;
	CHECK_FALSE(std::filesystem::copy_file(Folder / "from.txt", Folder / "to.txt", Error));
	CHECK(Error == std::errc::file_exists);
	CHECK_FALSE(std::filesystem::exists(Folder / "none.txt"));
	CHECK(std::chrono::system_clock::now() - std::chrono::clock_cast<std::chrono::system_clock>(std::filesystem::last_write_time(Folder / "to.txt")) < std::chrono::minutes(1));
	CHECK(std::filesystem::remove_all(Folder) == 3);
}
#endif
