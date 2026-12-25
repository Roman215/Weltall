#include "Kit/WebFetch.h"

#include <SDL3/SDL_loadso.h>
#include <SDL3/SDL_platform_defines.h>

#if !defined(SDL_PLATFORM_WINDOWS) && !defined(SDL_PLATFORM_APPLE)

namespace SdlKit
{
	namespace
	{
		// The system's own curl, found as the program runs: a system without one has no web here. What follows is its
		// interface as version 7 has it, which every library named libcurl.so.4 keeps.
		constexpr const char* LibraryNames[] = {"libcurl.so.4", "libcurl-gnutls.so.4"};

		enum EOption : int
		{
			Timeout = 13,
			NoProgress = 43,
			FollowRedirects = 52,
			NoSignal = 99,
			Protocols = 181,
			RedirectProtocols = 182,
			WriteData = 10001,
			Url = 10002,
			UserAgent = 10018,
			ProgressData = 10057,
			WriteFunction = 20011,
			PostFields = 10015,
			ProgressFunction = 20219,
		};
		constexpr int ResponseCode = 0x200002;
		constexpr long HttpAndHttps = 3;

		using FWrite = std::size_t (*)(char*, std::size_t, std::size_t, void*);
		using FProgress = int (*)(void*, long long, long long, long long, long long);

		/** The library's functions; bLoaded only where it has every one. */
		struct FCurl
		{
			FCurl()
			{
				for (const char* Name : LibraryNames)
				{
					SDL_SharedObject* const Library = SDL_LoadObject(Name);
					if (Library == nullptr)
					{
						continue;
					}
					// It stays loaded: what it leaves for the program's end must find it.
					bLoaded = Find(Library, "curl_easy_init", Init) && Find(Library, "curl_easy_setopt", Set) && Find(Library, "curl_easy_perform", Perform)
						&& Find(Library, "curl_easy_getinfo", Info) && Find(Library, "curl_easy_cleanup", Close);
					if (bLoaded)
					{
						return;
					}
				}
			}

			template <typename TFunction>
			static bool Find(SDL_SharedObject* Library, const char* Name, TFunction& Found)
			{
				Found = reinterpret_cast<TFunction>(SDL_LoadFunction(Library, Name));
				return Found != nullptr;
			}

			void* (*Init)() = nullptr;
			int (*Set)(void*, int, ...) = nullptr;
			int (*Perform)(void*) = nullptr;
			int (*Info)(void*, int, ...) = nullptr;
			void (*Close)(void*) = nullptr;
			bool bLoaded = false;
		};

		std::size_t Take(char* Piece, std::size_t Size, std::size_t Count, void* Body)
		{
			std::string& Read = *static_cast<std::string*>(Body);
			if (Read.size() + Size * Count > MostPageBytes)
			{
				return 0;
			}
			Read.append(Piece, Size * Count);
			return Size * Count;
		}

		int StopWhenAsked(void* bStopped, long long, long long, long long, long long)
		{
			return *static_cast<const std::atomic<bool>*>(bStopped) ? 1 : 0;
		}
	}

	FWebPage FetchWebPage(const FWebQuery& Query, const std::atomic<bool>& bStopped)
	{
		static const FCurl Curl;
		void* const Request = Curl.bLoaded ? Curl.Init() : nullptr;
		if (Request == nullptr)
		{
			return {};
		}
		FWebPage Page;
		Curl.Set(Request, Url, Query.Address.c_str());
		Curl.Set(Request, UserAgent, Query.Agent.c_str());
		if (!Query.Form.empty())
		{
			// Sent as a form's fields are, which the library names by itself.
			Curl.Set(Request, PostFields, Query.Form.c_str());
		}
		Curl.Set(Request, Timeout, static_cast<long>(AnswerSeconds));
		Curl.Set(Request, NoSignal, 1L);
		Curl.Set(Request, FollowRedirects, 1L);
		Curl.Set(Request, Protocols, HttpAndHttps);
		Curl.Set(Request, RedirectProtocols, HttpAndHttps);
		Curl.Set(Request, WriteFunction, static_cast<FWrite>(&Take));
		Curl.Set(Request, WriteData, &Page.Body);
		Curl.Set(Request, NoProgress, 0L);
		Curl.Set(Request, ProgressFunction, static_cast<FProgress>(&StopWhenAsked));
		Curl.Set(Request, ProgressData, &bStopped);
		long Status = 0;
		const bool bAnswered = Curl.Perform(Request) == 0 && Curl.Info(Request, ResponseCode, &Status) == 0;
		Curl.Close(Request);
		if (!bAnswered)
		{
			return {};
		}
		Page.Status = static_cast<int>(Status);
		return Page;
	}
}
#endif
