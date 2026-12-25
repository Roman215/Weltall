#include "App/SystemWebPages.h"
#include "Host/UpdateCheck.h"
#include "Kit/WebFetch.h"
#include "Kit/WebRequest.h"

#include <SDL3/SDL_timer.h>
#include <catch_amalgamated.hpp>

#include <optional>
#include <string>

namespace
{
	/** The answer to a request, waited for past the time a server has: some systems drop what others refuse at once. */
	std::optional<SdlKit::FWebPage> AnswerTo(SdlKit::FWebRequest& Request)
	{
		for (int Waited = 0; Waited < (SdlKit::AnswerSeconds + 5) * 100; ++Waited)
		{
			if (std::optional<SdlKit::FWebPage> Page = Request.Take())
			{
				return Page;
			}
			SDL_Delay(10);
		}
		return std::nullopt;
	}
}

TEST_CASE("A web request nobody answers ends with no status and no page", "[Sdl]")
{
	// Nothing listens at this computer's own port 1, and the second is no address: neither test leaves the computer.
	for (const char* Address : {"http://127.0.0.1:1/latest", "no address"})
	{
		CAPTURE(Address);
		SdlKit::FWebRequest Request({Address, "Weltall/Test"});
		const std::optional<SdlKit::FWebPage> Page = AnswerTo(Request);
		REQUIRE(Page);
		CHECK(Page->Status == 0);
		CHECK(Page->Body.empty());
		CHECK_FALSE(Request.Take());
	}
}

TEST_CASE("A web request can be given up before its answer", "[Sdl]")
{
	const Uint64 Begun = SDL_GetTicks();
	{
		const SdlKit::FWebRequest Request({"http://127.0.0.1:1/latest", "Weltall/Test"});
	}
	CHECK(SDL_GetTicks() - Begun < 10000);
}

// Asks GitHub itself, so it runs only when it is named: WeltallSdlTests "[Web]".
TEST_CASE("The newest release is learnt from GitHub", "[.][Web]")
{
	Weltall::Sdl::FSystemWebPages Web;
	std::string Told;
	Weltall::FUpdateCheck Updates(Web, "0.0.1", [&Told](const std::string& Line) { Told = Line; });
	REQUIRE(Updates.Check());
	for (int Waited = 0; Waited < 3000 && Updates.News().State == Weltall::EUpdateState::Asking; ++Waited)
	{
		SDL_Delay(10);
	}
	CAPTURE(Told);
	CHECK(Updates.News().State == Weltall::EUpdateState::Newer);
	CHECK_FALSE(Updates.News().Version.empty());
	WARN(Told);
}
