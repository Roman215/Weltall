#include "Kit/WebFetch.h"

#include <SDL3/SDL_platform_defines.h>

#if defined(SDL_PLATFORM_WINDOWS)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>

namespace SdlKit
{
	namespace
	{
		/** A WinHTTP handle, closed as it goes. */
		class FHandle
		{
		public:
			explicit FHandle(HINTERNET InHandle) : Handle(InHandle) {}
			~FHandle()
			{
				if (Handle != nullptr)
				{
					WinHttpCloseHandle(Handle);
				}
			}
			FHandle(const FHandle&) = delete;
			FHandle& operator=(const FHandle&) = delete;

			operator HINTERNET() const { return Handle; }

		private:
			HINTERNET Handle;
		};

		std::wstring Wide(const std::string& Text)
		{
			const int Length = static_cast<int>(Text.size());
			std::wstring Converted(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, Text.data(), Length, nullptr, 0)), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, Text.data(), Length, Converted.data(), static_cast<int>(Converted.size()));
			return Converted;
		}

		HINTERNET OpenSession(const std::wstring& Agent)
		{
			// Windows 7 has no automatic proxy to ask for.
			const HINTERNET Session = WinHttpOpen(Agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
			return Session != nullptr ? Session : WinHttpOpen(Agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
		}
	}

	FWebPage FetchWebPage(const FWebQuery& Query, const std::atomic<bool>& bStopped)
	{
		const std::wstring Url = Wide(Query.Address);
		URL_COMPONENTS Parts{};
		Parts.dwStructSize = sizeof(Parts);
		Parts.dwHostNameLength = Parts.dwUrlPathLength = Parts.dwExtraInfoLength = static_cast<DWORD>(-1);
		if (!WinHttpCrackUrl(Url.c_str(), 0, 0, &Parts))
		{
			return {};
		}
		const std::wstring Host(Parts.lpszHostName, Parts.dwHostNameLength);
		const std::wstring Path(Parts.lpszUrlPath, Parts.dwUrlPathLength + Parts.dwExtraInfoLength);

		const FHandle Session(OpenSession(Wide(Query.Agent)));
		if (Session == nullptr)
		{
			return {};
		}
		// Older versions of Windows know these and leave them off.
		DWORD Protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
		WinHttpSetOption(Session, WINHTTP_OPTION_SECURE_PROTOCOLS, &Protocols, sizeof(Protocols));
		constexpr int Wait = AnswerSeconds * 1000;
		WinHttpSetTimeouts(Session, Wait, Wait, Wait, Wait);
		const FHandle Server(WinHttpConnect(Session, Host.c_str(), Parts.nPort, 0));
		if (Server == nullptr)
		{
			return {};
		}
		const DWORD Secure = Parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
		const bool bPosts = !Query.Form.empty();
		const std::wstring Headers = bPosts ? L"Content-Type: " + Wide(FormType) : std::wstring();
		std::string Form = Query.Form;
		const DWORD FormSize = static_cast<DWORD>(Form.size());
		const FHandle Request(WinHttpOpenRequest(Server, bPosts ? L"POST" : L"GET", Path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, Secure));
		if (Request == nullptr || !WinHttpSendRequest(Request, Headers.c_str(), static_cast<DWORD>(Headers.size()), Form.data(), FormSize, FormSize, 0)
			|| !WinHttpReceiveResponse(Request, nullptr))
		{
			return {};
		}
		DWORD Status = 0;
		DWORD StatusSize = sizeof(Status);
		if (!WinHttpQueryHeaders(Request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &Status, &StatusSize, WINHTTP_NO_HEADER_INDEX))
		{
			return {};
		}
		FWebPage Page{static_cast<int>(Status)};
		char Piece[16 * 1024];
		for (DWORD Read = 0; WinHttpReadData(Request, Piece, sizeof(Piece), &Read);)
		{
			if (Read == 0)
			{
				return Page;
			}
			Page.Body.append(Piece, Read);
			if (bStopped || Page.Body.size() > MostPageBytes)
			{
				break;
			}
		}
		return {};
	}
}
#endif
