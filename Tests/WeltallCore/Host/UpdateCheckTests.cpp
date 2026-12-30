#include "Host/UpdateCheck.h"
#include "Host/WebPages.h"

#include <catch_amalgamated.hpp>

#include <vector>

using namespace Weltall;

namespace
{
	/** The web as the test plays it: what was asked for and opened, and the answer the test gives. */
	class FFakeWeb final : public IWebPages
	{
	public:
		uint32 Ask(const FWebQuery& Query) override
		{
			Asked.push_back(Query.Address);
			return bReaches ? static_cast<uint32>(Asked.size()) : 0;
		}
		std::optional<FWebAnswer> TakeAnswer(uint32 Number) override
		{
			CHECK(Number == Asked.size());
			std::optional<FWebAnswer> Taken;
			Taken.swap(Answer);
			return Taken;
		}
		bool Open(const std::string& Address) override
		{
			Opened.push_back(Address);
			return bReaches;
		}

		std::vector<std::string> Asked;
		std::vector<std::string> Opened;
		std::optional<FWebAnswer> Answer;
		bool bReaches = true;
	};

	/** The release service's answer, with a tag, its notes naming another. */
	std::string Release(const std::string& Tag)
	{
		return R"({"url": "https://example.org/1", "body": "Its \"tag_name\": \"v9.9.9\" is not this.", "tag_name" : ")" + Tag + R"(", "name": "Weltall"})";
	}

	/** What the check knows after Body answered a check of Version's. */
	FUpdateNews After(const std::string& Version, const std::string& Body, int32 Status = 200)
	{
		FFakeWeb Web;
		FUpdateCheck Check(Web, Version, [](const std::string&) {});
		REQUIRE(Check.Check());
		Web.Answer = {Status, Body};
		return Check.News();
	}
}

TEST_CASE("The update check asks once at a time and tells a newer release from the one running", "[Host][Updates]")
{
	FFakeWeb Web;
	std::vector<std::string> Lines;
	FUpdateCheck Check(Web, "1.0.5", [&](const std::string& Line) { Lines.push_back(Line); });
	CHECK(Check.News() == FUpdateNews{EUpdateState::Unasked});
	CHECK(Web.Asked.empty());

	REQUIRE(Check.Check());
	CHECK(Web.Asked == std::vector<std::string>{std::string(FUpdateCheck::ReleaseAddress)});
	CHECK(Check.News() == FUpdateNews{EUpdateState::Asking});
	CHECK_FALSE(Check.Check());
	CHECK(Web.Asked.size() == 1);

	Web.Answer = {200, Release("v1.0.6")};
	CHECK(Check.News() == FUpdateNews{EUpdateState::Newer, "1.0.6"});
	CHECK(Check.News() == FUpdateNews{EUpdateState::Newer, "1.0.6"});
	CHECK(Lines.size() == 1);

	CHECK(Check.OpenPage());
	CHECK(Web.Opened == std::vector<std::string>{std::string(FUpdateCheck::PageAddress)});
}

TEST_CASE("The update check compares versions by their numbers", "[Host][Updates]")
{
	CHECK(After("1.0.5", Release("v1.0.5")) == FUpdateNews{EUpdateState::Current});
	CHECK(After("1.0.5", Release("1.0.4")) == FUpdateNews{EUpdateState::Current});
	CHECK(After("1.0.9", Release("v1.0.10")) == FUpdateNews{EUpdateState::Newer, "1.0.10"});
	CHECK(After("1.9.9", Release("v2.0")) == FUpdateNews{EUpdateState::Newer, "2.0.0"});
	CHECK(After("1.0.5", Release("v1.0.5.1")) == FUpdateNews{EUpdateState::Newer, "1.0.5.1"});
}

TEST_CASE("A test build is told of the release it was made for, and of no older one", "[Host][Updates]")
{
	CHECK(After("1.1.3-test1", Release("v1.1.2")) == FUpdateNews{EUpdateState::Current});
	CHECK(After("1.1.3-test1", Release("v1.1.3")) == FUpdateNews{EUpdateState::Newer, "1.1.3"});
	CHECK(After("1.1.3-test12", Release("v1.1.4")) == FUpdateNews{EUpdateState::Newer, "1.1.4"});
}

TEST_CASE("An answer that names no version leaves the update check without one, and it can ask again", "[Host][Updates]")
{
	for (const std::string& Body : {std::string(), std::string("{}"), std::string("\"tag_name\""), std::string("\"tag_name\": 7"), std::string("\"tag_name\": \"v1.0.6"),
			 Release(""), Release("nightly"), Release("v1.0.6-beta"), Release("v1..6"), Release("v1.2.3.4.5"), Release("v99999999.0.0")})
	{
		INFO(Body);
		CHECK(After("1.0.5", Body) == FUpdateNews{EUpdateState::Failed});
	}
	CHECK(After("1.0.5", Release("v1.0.6"), 403) == FUpdateNews{EUpdateState::Failed});
	CHECK(After("1.0.5", "", 0) == FUpdateNews{EUpdateState::Failed});

	FFakeWeb Web;
	FUpdateCheck Check(Web, "1.0.5", [](const std::string&) {});
	Web.bReaches = false;
	CHECK_FALSE(Check.Check());
	CHECK(Check.News() == FUpdateNews{EUpdateState::Failed});
	CHECK_FALSE(Check.OpenPage());
	Web.bReaches = true;
	REQUIRE(Check.Check());
	Web.Answer = {200, Release("v1.0.5")};
	CHECK(Check.News() == FUpdateNews{EUpdateState::Current});
}
