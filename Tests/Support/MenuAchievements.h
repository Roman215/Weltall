#pragma once

#include "Graphics/Texture.h"
#include "Menu/MenuAchievements.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace Weltall::Testing
{
	/** Achievements as a test sets them, and what the menu asked of them. */
	class FMenuAchievements final : public IMenuAchievements
	{
	public:
		FAchievementsStatus Status() const override { return Now; }
		bool SignIn(const std::string& Name, const std::string& Password) override
		{
			SignedInWith = {Name, Password};
			Now = {EAchievementsState::SigningIn};
			return true;
		}
		void SignOut() override
		{
			++SignOuts;
			Now = {};
		}
		std::vector<FAchievement> List() override { return Listed; }
		const FImageRgba8* Badge(const std::string& Name) override
		{
			const auto Found = Pictures.find(Name);
			return Found != Pictures.end() ? &Found->second : nullptr;
		}

		/** A picture of one color. */
		static FImageRgba8 Colored(uint8 Red, uint8 Green, uint8 Blue)
		{
			FImageRgba8 Image{64, 64, {}};
			for (int32 Pixel = 0; Pixel < 64 * 64; ++Pixel)
			{
				Image.Pixels.insert(Image.Pixels.end(), {Red, Green, Blue, 0xFF});
			}
			return Image;
		}

		FAchievementsStatus Now;
		std::vector<FAchievement> Listed{
			{"Fists of Fury", "Win a battle.", 5, false, "3/10", "2"},
			{"Guns Don't Kill People, People Kill People", "Defeat the guard of the third floor without boosting, healing or letting a single hit through to the party.", 10, false, "", "3"},
			{"Lahan", "Leave the village.", 1, true, "", "1"},
		};
		std::map<std::string, FImageRgba8> Pictures;
		std::pair<std::string, std::string> SignedInWith;
		int32 SignOuts = 0;
	};
}
