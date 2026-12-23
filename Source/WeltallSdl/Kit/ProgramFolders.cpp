#include "Kit/ProgramFolders.h"

#include <SDL3/SDL_filesystem.h>

#if defined(SDL_PLATFORM_WINDOWS)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <objbase.h>
#include <shlobj.h>
#elif defined(SDL_PLATFORM_MACOS)
#include <CoreFoundation/CoreFoundation.h>

#include <climits>
#include <dlfcn.h>
#endif

namespace SdlKit
{
	namespace
	{
		std::filesystem::path FolderOf(const char* Folder)
		{
			return Folder != nullptr ? std::filesystem::path(reinterpret_cast<const char8_t*>(Folder)) : std::filesystem::path();
		}

#if defined(SDL_PLATFORM_MACOS)
		/**
		 * Where the player has a bundle. The system runs one that was downloaded and not moved since from a place of its own making,
		 * with nothing beside it; the functions that tell are not in its headers.
		 */
		std::filesystem::path PlayersPlace(const std::filesystem::path& Bundle)
		{
			using FIsTranslocated = Boolean (*)(CFURLRef, bool*, CFErrorRef*);
			using FOriginalPath = CFURLRef (*)(CFURLRef, CFErrorRef*);
			void* const Security = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY);
			const auto IsTranslocated = Security != nullptr ? reinterpret_cast<FIsTranslocated>(dlsym(Security, "SecTranslocateIsTranslocatedURL")) : nullptr;
			const auto OriginalPath = Security != nullptr ? reinterpret_cast<FOriginalPath>(dlsym(Security, "SecTranslocateCreateOriginalPathForURL")) : nullptr;
			std::filesystem::path Place = Bundle;
			const std::string& Name = Bundle.native();
			const CFURLRef Url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(Name.c_str()), static_cast<CFIndex>(Name.size()), true);
			bool bTranslocated = false;
			if (Url != nullptr && IsTranslocated != nullptr && OriginalPath != nullptr && IsTranslocated(Url, &bTranslocated, nullptr) && bTranslocated)
			{
				if (const CFURLRef Original = OriginalPath(Url, nullptr))
				{
					UInt8 Path[PATH_MAX] = {};
					if (CFURLGetFileSystemRepresentation(Original, true, Path, sizeof(Path)))
					{
						Place = reinterpret_cast<const char*>(Path);
					}
					CFRelease(Original);
				}
			}
			if (Url != nullptr)
			{
				CFRelease(Url);
			}
			return Place;
		}
#endif
	}

	std::filesystem::path ContentFolder()
	{
		return FolderOf(SDL_GetBasePath());
	}

	std::filesystem::path ProgramFolder()
	{
#if defined(SDL_PLATFORM_IOS)
		return FolderOf(SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS));
#else
		const std::filesystem::path Content = ContentFolder();
#if defined(SDL_PLATFORM_MACOS)
		// Weltall.app/Contents/Resources/: the folder the bundle itself is in.
		const std::filesystem::path Bundle = Content.parent_path().parent_path().parent_path();
		if (Bundle.extension() == ".app")
		{
			return PlayersPlace(Bundle).parent_path();
		}
#endif
		return Content;
#endif
	}

	std::filesystem::path UserFolder()
	{
#if defined(SDL_PLATFORM_WINDOWS)
		std::filesystem::path Folder;
		PWSTR Known = nullptr;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &Known)))
		{
			Folder = Known;
		}
		CoTaskMemFree(Known);
		return Folder;
#else
		return FolderOf(SDL_GetUserFolder(SDL_FOLDER_HOME));
#endif
	}
}
