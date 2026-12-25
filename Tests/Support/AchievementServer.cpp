#include "Support/AchievementServer.h"

#include "Graphics/Png.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>

namespace Weltall::Testing
{
	namespace
	{
		constexpr std::array<std::string_view, 2> KnownDiscs{"1bde22c83a069c43cb32b8521bfdf7ae", "02ba8ee8c226923babe876bdf3a8f401"};

		constexpr const char* Set = R"({"Success":true,"GameId":7,"Title":"The Game","ImageIconUrl":"https://example.org/Images/1.png","RichPresenceGameId":7,
			"RichPresencePatch":"","ConsoleId":12,"Sets":[{"Title":null,"Type":"core","AchievementSetId":70,"GameId":7,"ImageIconUrl":"https://example.org/Images/1.png",
			"Achievements":[
			{"ID":101000001,"MemAddr":"1=1.300.","Title":"Warning: Unknown Emulator","Description":"Hardcore unlocks cannot be earned using this emulator.","Points":0,"Author":"",
			 "Modified":1,"Created":1,"BadgeName":"00000","Flags":3,"Type":null,"Rarity":0,"RarityHardcore":0,"BadgeURL":"https://example.org/Badge/00000.png","BadgeLockedURL":"https://example.org/Badge/00000_lock.png"},
			{"ID":1,"MemAddr":"0xX04f34c=9999","Title":"Before","Description":"Unlocked before.","Points":5,"Author":"",
			 "Modified":1,"Created":1,"BadgeName":"00001","Flags":3,"Type":null,"Rarity":0,"RarityHardcore":0,"BadgeURL":"https://example.org/Badge/00001.png","BadgeLockedURL":"https://example.org/Badge/00001_lock.png"},
			{"ID":2,"MemAddr":"0xX059488=10","Title":"Ten","Description":"Wait for ten vertical blanks.","Points":10,"Author":"",
			 "Modified":1,"Created":1,"BadgeName":"00002","Flags":3,"Type":null,"Rarity":0,"RarityHardcore":0,"BadgeURL":"https://example.org/Badge/00002.png","BadgeLockedURL":"https://example.org/Badge/00002_lock.png"},
			{"ID":3,"MemAddr":"M:1=1.100000.","Title":"Patience","Description":"Wait for a long while.","Points":25,"Author":"",
			 "Modified":1,"Created":1,"BadgeName":"00003","Flags":3,"Type":null,"Rarity":0,"RarityHardcore":0,"BadgeURL":"http://example.org/Badge/00003.png","BadgeLockedURL":"https://example.org/Badge/00003_lock.png"}],
			"Leaderboards":[]}]})";

		bool Has(const FWebQuery& Query, std::string_view Field)
		{
			const std::string Fields = "&" + Query.Form + "&";
			return Fields.find("&" + std::string(Field) + "&") != std::string::npos;
		}
	}

	uint32 FAchievementServer::Ask(const FWebQuery& Query)
	{
		// The service wants the port's name and the library's on everything it is asked.
		CHECK(Query.Agent.starts_with("Weltall/1.2.3 ("));
		CHECK(Query.Agent.find(") rcheevos/12.5") != std::string::npos);
		Asked.push_back(Query);
		Answers[++LastNumber] = bReached ? AnswerTo(Query) : FWebAnswer{};
		return LastNumber;
	}

	std::optional<FWebAnswer> FAchievementServer::TakeAnswer(uint32 Number)
	{
		const auto Found = Answers.find(Number);
		if (Found == Answers.end())
		{
			return std::nullopt;
		}
		FWebAnswer Answer = std::move(Found->second);
		Answers.erase(Found);
		return Answer;
	}

	bool FAchievementServer::WasAsked(std::string_view Kind, std::string_view Field) const
	{
		return std::ranges::any_of(Asked, [&](const FWebQuery& Query) { return Has(Query, "r=" + std::string(Kind)) && (Field.empty() || Has(Query, Field)); });
	}

	FWebAnswer FAchievementServer::AnswerTo(const FWebQuery& Query)
	{
		if (Query.Address.starts_with("https://example.org/Badge/"))
		{
			++PicturesAsked;
			const std::vector<uint8> Pixels(64 * 64 * 4, 0xFF);
			const std::vector<uint8> File = WritePng(Pixels, 64, 64);
			return {200, std::string(File.begin(), File.end())};
		}
		if (Has(Query, "r=login2"))
		{
			if (Has(Query, "u=Fei") && (Has(Query, "p=Slam") || Has(Query, "t=Relics")))
			{
				return {200, R"({"Success":true,"User":"Fei","AvatarUrl":"https://example.org/Fei.png","Token":"Relics","Score":0,"SoftcoreScore":5,"Messages":0,"Permissions":1,"AccountType":"Registered"})"};
			}
			return {401, R"({"Success":false,"Status":401,"Code":"invalid_credentials","Error":"Invalid user/password combination. Please try again."})"};
		}
		const bool bKnown = bKnowsDiscs && std::ranges::any_of(KnownDiscs, [&](std::string_view Disc) { return Has(Query, "m=" + std::string(Disc)); });
		if (Has(Query, "r=gameid"))
		{
			return {200, bKnown ? R"({"Success":true,"GameID":7})" : R"({"Success":true,"GameID":0})"};
		}
		// Everything else is asked with the token alone.
		CHECK(Has(Query, "u=Fei"));
		CHECK(Has(Query, "t=Relics"));
		CHECK(Query.Form.find("Slam") == std::string::npos);
		if (Has(Query, "r=achievementsets"))
		{
			return bKnown ? FWebAnswer{200, Set} : FWebAnswer{404, R"({"Success":false,"Status":404,"Code":"not_found","Error":"Unknown game"})"};
		}
		if (Has(Query, "r=startsession"))
		{
			return {200, R"({"Success":true,"ServerNow":1700000000,"Unlocks":[{"ID":1,"When":1600000000}],"HardcoreUnlocks":[]})"};
		}
		if (Has(Query, "r=awardachievement"))
		{
			// Casual unlocks alone.
			CHECK(Has(Query, "h=0"));
			return {200, R"({"Success":true,"AchievementID":2,"Score":0,"SoftcoreScore":15,"AchievementsRemaining":1})"};
		}
		return {200, R"({"Success":true})"};
	}
}
