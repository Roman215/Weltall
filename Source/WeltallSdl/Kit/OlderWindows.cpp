// The compiler's runtime library asks Windows for functions Windows 7 is without, so that no program made with it would
// start there. The linker finds these in place of the system's: they go to the system's own where it has them, and do
// what the library needs of them with older ones where it has not.

#include <SDL3/SDL_platform_defines.h>

#if defined(SDL_PLATFORM_WINDOWS)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace
{
	/** The system's function of a name; null where it has none. */
	template <typename TFunction>
	TFunction Own(const char* Name)
	{
		return reinterpret_cast<TFunction>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), Name)));
	}

	HANDLE WINAPI CreateFileAnywhere(LPCWSTR Name, DWORD Access, DWORD Share, DWORD Disposition, LPCREATEFILE2_EXTENDED_PARAMETERS Extra)
	{
		static const auto System = Own<decltype(&CreateFile2)>("CreateFile2");
		if (System != nullptr)
		{
			return System(Name, Access, Share, Disposition, Extra);
		}
		const CREATEFILE2_EXTENDED_PARAMETERS Given = Extra != nullptr ? *Extra : CREATEFILE2_EXTENDED_PARAMETERS{};
		return CreateFileW(Name, Access, Share, Given.lpSecurityAttributes, Disposition, Given.dwFileAttributes | Given.dwFileFlags | Given.dwSecurityQosFlags,
			Given.hTemplateFile);
	}

	HRESULT WINAPI CopyFileAnywhere(PCWSTR From, PCWSTR To, COPYFILE2_EXTENDED_PARAMETERS* Extra)
	{
		static const auto System = Own<decltype(&CopyFile2)>("CopyFile2");
		if (System != nullptr)
		{
			return System(From, To, Extra);
		}
		const COPYFILE2_EXTENDED_PARAMETERS Given = Extra != nullptr ? *Extra : COPYFILE2_EXTENDED_PARAMETERS{};
		return CopyFileExW(From, To, nullptr, nullptr, Given.pfCancel, Given.dwCopyFlags) ? S_OK : HRESULT_FROM_WIN32(GetLastError());
	}

	void WINAPI GetPreciseTimeAnywhere(LPFILETIME Time)
	{
		static const auto System = Own<decltype(&GetSystemTimePreciseAsFileTime)>("GetSystemTimePreciseAsFileTime");
		(System != nullptr ? System : &GetSystemTimeAsFileTime)(Time);
	}
}

// By the names a program's calls into a library go through.
extern "C"
{
	extern const decltype(&CreateFile2) __imp_CreateFile2 = &CreateFileAnywhere;
	extern const decltype(&CopyFile2) __imp_CopyFile2 = &CopyFileAnywhere;
	extern const decltype(&GetSystemTimePreciseAsFileTime) __imp_GetSystemTimePreciseAsFileTime = &GetPreciseTimeAnywhere;
}
#endif
