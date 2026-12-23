#include "Kit/CrashReport.h"

#include "Kit/Window.h"

#include <SDL3/SDL_platform_defines.h>

#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>

#if defined(SDL_PLATFORM_WINDOWS)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <dbghelp.h>
#else
#include <execinfo.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace SdlKit
{
	namespace
	{
		constexpr int MostCalls = 62;

#if defined(SDL_PLATFORM_WINDOWS)
		/** What the system itself gives a program that ends itself. */
		constexpr DWORD EndedItself = 0x40000015;
		/** Room to report in for a thread that ran out of its stack. */
		constexpr ULONG StackKept = 64 * 1024;

		/** All a crash needs, made while the program is well: its memory may be what broke. */
		struct FPlace
		{
			std::wstring Log;
			std::wstring Dump;
			std::wstring Title;
			std::wstring Message;
			bool bTells = false;
		};
		const FPlace* Place = nullptr;

		std::wstring Wide(const std::string& Text)
		{
			return std::filesystem::path(reinterpret_cast<const char8_t*>(Text.c_str())).wstring();
		}

		void AddLine(HANDLE File, const char* Line, int Length)
		{
			DWORD Written = 0;
			WriteFile(File, Line, static_cast<DWORD>(Length), &Written, nullptr);
		}

		/** A place in the program or one of its libraries, as "name.dll+0x1234". */
		void AddCall(HANDLE File, const void* Address)
		{
			HMODULE Module = nullptr;
			wchar_t Path[MAX_PATH] = L"";
			GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(Address), &Module);
			GetModuleFileNameW(Module, Path, MAX_PATH);
			const wchar_t* const Folder = Module != nullptr ? wcsrchr(Path, L'\\') : nullptr;
			char Name[MAX_PATH] = "?";
			WideCharToMultiByte(CP_UTF8, 0, Folder != nullptr ? Folder + 1 : L"?", -1, Name, sizeof(Name), nullptr, nullptr);
			char Line[MAX_PATH + 32];
			const auto Offset = reinterpret_cast<std::uintptr_t>(Address) - reinterpret_cast<std::uintptr_t>(Module);
			AddLine(File, Line, std::snprintf(Line, sizeof(Line), "  %s+0x%llx\r\n", Name, static_cast<unsigned long long>(Offset)));
		}

		void WriteLog(const EXCEPTION_RECORD& Crash)
		{
			const HANDLE File = CreateFileW(Place->Log.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (File == INVALID_HANDLE_VALUE)
			{
				return;
			}
			char Line[96];
			AddLine(File, Line, std::snprintf(Line, sizeof(Line), "Error: The program crashed: 0x%08lx, called from\r\n", Crash.ExceptionCode));
			AddCall(File, Crash.ExceptionAddress);
			void* Calls[MostCalls] = {};
			const USHORT Count = CaptureStackBackTrace(0, MostCalls, Calls, nullptr);
			for (USHORT Index = 0; Index < Count; ++Index)
			{
				AddCall(File, Calls[Index]);
			}
			CloseHandle(File);
		}

		void WriteDump(EXCEPTION_POINTERS* Crash)
		{
			const HANDLE File = CreateFileW(Place->Dump.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (File == INVALID_HANDLE_VALUE)
			{
				return;
			}
			MINIDUMP_EXCEPTION_INFORMATION Thread{GetCurrentThreadId(), Crash, FALSE};
			constexpr auto Kind = static_cast<MINIDUMP_TYPE>(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);
			MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), File, Kind, &Thread, nullptr, nullptr);
			CloseHandle(File);
		}

		DWORD WINAPI Tell(void*)
		{
			MessageBoxW(nullptr, Place->Message.c_str(), Place->Title.c_str(), MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
			return 0;
		}

		LONG WINAPI Crashed(EXCEPTION_POINTERS* Crash)
		{
			static std::atomic<DWORD> Reporting = 0;
			DWORD None = 0;
			if (!Reporting.compare_exchange_strong(None, GetCurrentThreadId()))
			{
				if (None != GetCurrentThreadId())
				{
					// Another thread's crash, most often of the same cause: the program ends with the first one's report.
					Sleep(INFINITE);
				}
				return EXCEPTION_EXECUTE_HANDLER;
			}
			WriteLog(*Crash->ExceptionRecord);
			WriteDump(Crash);
			if (Place->bTells)
			{
				// From a thread of its own: this one would hand the message's window what waits for the game's.
				if (const HANDLE Teller = CreateThread(nullptr, 0, &Tell, nullptr, 0, nullptr))
				{
					WaitForSingleObject(Teller, INFINITE);
				}
			}
			return EXCEPTION_EXECUTE_HANDLER;
		}

		void Aborted(int)
		{
			CONTEXT Context{};
			RtlCaptureContext(&Context);
			EXCEPTION_RECORD Record{};
			Record.ExceptionCode = EndedItself;
			Record.ExceptionAddress = reinterpret_cast<void*>(&Aborted);
			EXCEPTION_POINTERS Crash{&Record, &Context};
			Crashed(&Crash);
			TerminateProcess(GetCurrentProcess(), EndedItself);
		}
#else
		constexpr int CrashSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT};
		int LogFile = -1;
		/** Where the handler runs: the thread's own stack may have run out. */
		alignas(16) char HandlerStack[64 * 1024];

		void AddLine(const char* Line, int Length)
		{
			[[maybe_unused]] const ssize_t Written = write(LogFile, Line, static_cast<std::size_t>(Length));
		}

		void Crashed(int Signal, siginfo_t* Info, void*)
		{
			static std::atomic_flag bReporting = ATOMIC_FLAG_INIT;
			if (!bReporting.test_and_set())
			{
				char Line[96];
				AddLine(Line, std::snprintf(Line, sizeof(Line), "Error: The program crashed: signal %d (%d) at %p, called from\n", Signal, Info->si_code, Info->si_addr));
				void* Calls[MostCalls] = {};
				backtrace_symbols_fd(Calls, backtrace(Calls, MostCalls), LogFile);
			}
			// The system's own way with it is back in place.
			raise(Signal);
		}
#endif
	}

	std::filesystem::path CrashDumpOf(const std::filesystem::path& Log)
	{
		std::filesystem::path Dump = Log;
		Dump.replace_filename(Log.stem()) += "-crash.dmp";
		return Dump;
	}

	void ReportCrashes(const std::filesystem::path& Log, [[maybe_unused]] const std::string& Title, [[maybe_unused]] const std::string& Message)
	{
#if defined(SDL_PLATFORM_WINDOWS)
		// Kept to the program's end, as its handlers are.
		Place = new FPlace{Log.wstring(), CrashDumpOf(Log).wstring(), Wide(Title), Wide(Message), !IsUnattended()};
		ULONG Kept = StackKept;
		SetThreadStackGuarantee(&Kept);
		SetUnhandledExceptionFilter(&Crashed);
		std::signal(SIGABRT, &Aborted);
		_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#else
		LogFile = open(Log.c_str(), O_WRONLY | O_APPEND | O_CLOEXEC);
		if (LogFile < 0)
		{
			return;
		}
		// The first call loads what it needs, which a broken program may not be able to.
		void* Call = nullptr;
		backtrace(&Call, 1);
		stack_t Stack{};
		Stack.ss_sp = HandlerStack;
		Stack.ss_size = sizeof(HandlerStack);
		sigaltstack(&Stack, nullptr);
		struct sigaction Action{};
		Action.sa_sigaction = &Crashed;
		Action.sa_flags = SA_SIGINFO | SA_ONSTACK | static_cast<int>(SA_RESETHAND);
		sigemptyset(&Action.sa_mask);
		for (const int Signal : CrashSignals)
		{
			sigaction(Signal, &Action, nullptr);
		}
#endif
	}
}
