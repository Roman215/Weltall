#include "Game/AchievementBanner.h"
#include "Graphics/Texture.h"
#include "Menu/OptionsText.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"
#include "Support/MenuAchievements.h"

#include <catch_amalgamated.hpp>

using namespace Weltall;

TEST_CASE("Each achievement unlocked is shown for its time, one after another, its picture as it comes", "[Game][Achievements]")
{
	FAchievementBanner Banner;
	CHECK_FALSE(Banner.IsShown());
	CHECK(Banner.Strength() == 0);
	Banner.Show("Lahan", 5, "1");
	Banner.Show("Dajil", 10, "2");
	CHECK(Banner.WantedPicture() == "1");
	Banner.SetPicture(Testing::FMenuAchievements::Colored(0xFF, 0, 0));
	CHECK(Banner.WantedPicture().empty());
	CHECK(Banner.Pictures(2).At(0, 0) == 0x801F);
	Banner.Advance(FAchievementBanner::HoldSeconds);
	CHECK(Banner.Strength() == 255);
	Banner.Advance(FAchievementBanner::FadeSeconds / 2);
	CHECK(Banner.Strength() == 127);
	Banner.Advance(FAchievementBanner::FadeSeconds / 2);
	CHECK(Banner.Strength() == 255);
	CHECK(Banner.WantedPicture() == "2");
	Banner.Advance(FAchievementBanner::HoldSeconds + FAchievementBanner::FadeSeconds);
	CHECK_FALSE(Banner.IsShown());
	Banner.Advance(100.0);
	Banner.Show("Blackmoon Forest", 5, "3");
	CHECK(Banner.Strength() == 255);
}

TEST_CASE("An unlocked achievement's lines stay on the screen beside its picture", "[Game][Achievements][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const FMesResident Resident = Testing::LoadMesResident(*Disc);
	FAchievementBanner Banner;
	std::array<FDrawList, FAchievementBanner::PartCount> Parts;
	Banner.Build(Resident.Font, Parts);
	for (const FDrawList& Part : Parts)
	{
		CHECK(Part.Primitives.empty());
	}
	Banner.Show(std::string(50, 'W'), 100, "1");
	Banner.Build(Resident.Font, Parts);
	CHECK(Parts[2].Primitives.empty());
	Banner.SetPicture(Testing::FMenuAchievements::Colored(0xFF, 0xFF, 0xFF));
	Banner.Build(Resident.Font, Parts);
	REQUIRE(Parts[2].Primitives.size() == 2);
	const float PictureEnd = Parts[2].Primitives[1].Corners[3].X;
	CHECK(Parts[2].Primitives[1].Corners[3].U == 64.0f);
	for (const std::size_t Line : {0, 1})
	{
		REQUIRE_FALSE(Parts[Line].Primitives.empty());
		for (const FDrawPrimitive& Sprite : Parts[Line].Primitives)
		{
			CHECK(Sprite.Corners[0].X > PictureEnd);
			CHECK(Sprite.Corners[3].X <= 320.0f);
		}
	}
}
