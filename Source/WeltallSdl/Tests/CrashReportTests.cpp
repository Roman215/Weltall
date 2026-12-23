#include "Kit/CrashReport.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_stdinc.h>
#include <catch_amalgamated.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace
{
	/** The log a run of this program that is to crash reports into, and how it crashes. */
	constexpr const char* LogVariable = "WELTALL_CRASH_LOG";
	constexpr const char* KindVariable = "WELTALL_CRASH_KIND";

#if defined(SDL_PLATFORM_WINDOWS)
	constexpr const char* ProgramName = "WeltallSdlTests.exe";
#else
	constexpr const char* ProgramName = "WeltallSdlTests";
#endif

	/** What stands between the place a call was made in and how far into it: macOS names the function, the others the program. */
#if defined(SDL_PLATFORM_APPLE)
	constexpr const char* Offset = " + ";
#else
	constexpr const char* Offset = "+0x";
#endif

	/** Calls itself until the stack has run out; what it keeps there and reads after the call keeps the compiler from making it a loop. */
	int Deeper(int Depth)
	{
		volatile int Room[1024] = {};
		Room[Depth % 1024] = Depth;
		return Depth >= 0 ? Deeper(Depth + 1) + Room[Depth % 1024] : 0;
	}

	/** Runs this program again to crash in a way, and the log it leaves. */
	std::string CrashedLog(const char* Kind, const std::filesystem::path& Log)
	{
		std::ofstream(Log) << "Started\n";
		const std::string Program = std::string(SDL_GetBasePath()) + ProgramName;
		const char* const Arguments[] = {Program.c_str(), "A run that crashes", nullptr};
		SDL_Environment* const Environment = SDL_CreateEnvironment(true);
		SDL_SetEnvironmentVariable(Environment, LogVariable, Log.string().c_str(), true);
		SDL_SetEnvironmentVariable(Environment, KindVariable, Kind, true);
		const SDL_PropertiesID Properties = SDL_CreateProperties();
		SDL_SetPointerProperty(Properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<char**>(Arguments));
		SDL_SetPointerProperty(Properties, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, Environment);
		SDL_SetNumberProperty(Properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
		SDL_SetNumberProperty(Properties, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
		SDL_Process* const Process = SDL_CreateProcessWithProperties(Properties);
		REQUIRE(Process != nullptr);
		int Status = 0;
		CHECK(SDL_WaitProcess(Process, true, &Status));
		CHECK(Status != 0);
		SDL_DestroyProcess(Process);
		SDL_DestroyProperties(Properties);
		SDL_DestroyEnvironment(Environment);
		std::ifstream File(Log);
		return {std::istreambuf_iterator<char>(File), {}};
	}
}

TEST_CASE("A run that crashes", "[.]")
{
	const char* const Log = SDL_getenv(LogVariable);
	const char* const Kind = SDL_getenv(KindVariable);
	REQUIRE(Log != nullptr);
	REQUIRE(Kind != nullptr);
	SdlKit::ReportCrashes(Log, "", "");
	if (std::string(Kind) == "abort")
	{
		std::abort();
	}
	if (std::string(Kind) == "stack")
	{
		std::exit(Deeper(0) == 0 ? 0 : 1);
	}
	int* volatile Nowhere = nullptr;
	*Nowhere = 1;
}

TEST_CASE("A crash is told in the log, with where it happened", "[CrashReport]")
{
	const std::filesystem::path Folder = std::filesystem::temp_directory_path() / "WeltallSdlCrashReport";
	std::filesystem::remove_all(Folder);
	REQUIRE(std::filesystem::create_directories(Folder));
	const std::filesystem::path Log = Folder / "Weltall.log";
	CHECK(SdlKit::CrashDumpOf(Log) == Folder / "Weltall-crash.dmp");
	for (const char* Kind : {"nowhere", "abort", "stack"})
	{
		INFO(Kind);
		const std::string Told = CrashedLog(Kind, Log);
		INFO(Told);
		CHECK(Told.starts_with("Started"));
		const std::size_t Report = Told.find("Error: The program crashed: ");
		REQUIRE(Report != std::string::npos);
		CHECK(Told.find(ProgramName, Report) != std::string::npos);
		CHECK(Told.find(Offset, Report) != std::string::npos);
#if defined(SDL_PLATFORM_WINDOWS)
		std::ifstream Dump(SdlKit::CrashDumpOf(Log), std::ios::binary);
		std::string Mark(4, '\0');
		Dump.read(Mark.data(), 4);
		CHECK(Mark == "MDMP");
		Dump.close();
		std::filesystem::remove(SdlKit::CrashDumpOf(Log));
#endif
	}
	std::filesystem::remove_all(Folder);
}
