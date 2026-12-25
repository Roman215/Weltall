#include "Support/MenuWords.h"

#include "Menu/MenuLanguage.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"
#include "Text/MesCharacters.h"

#include <catch_amalgamated.hpp>

#include <string>

namespace Weltall::Testing
{
	int32 WordsWidth(const FMesFont& Font, std::string_view Words)
	{
		constexpr std::string_view KeepsTogether = "\xC2\xA0";
		const FMesCode Space = *Font.CodeOf(' ');
		int32 Units = 0;
		std::string Lacking;
		for (std::size_t At = 0; At < Words.size();)
		{
			const FMesCharacterCode Drawn = PlainCodeAt(Font, Words.substr(At));
			const std::string_view Character = Words.substr(At, Drawn.Bytes);
			if (Drawn.Code == Space && Character != " " && Character != KeepsTogether)
			{
				Lacking += Character;
			}
			Units += Font.WidthUnits(Drawn.Code);
			At += Drawn.Bytes;
		}
		if (!Lacking.empty())
		{
			INFO(Words);
			CHECK(Lacking == "");
		}
		return Units * Font.UnitPixels();
	}

	void InEachMenuLanguage(const std::function<void(const FMesFont&)>& Check)
	{
		for (int32 Index = 0; Index < MenuLanguageCount; ++Index)
		{
			const EMenuLanguage Language = static_cast<EMenuLanguage>(Index);
			const FIso9660* Disc = Language == EMenuLanguage::Japanese ? FindDisc(EDiscRelease::JapanDisc1)
				: Language == EMenuLanguage::Russian ? FindRussianDisc(EDiscRelease::UsaDisc1) : FindDisc(EDiscRelease::UsaDisc1);
			if (Disc == nullptr)
			{
				continue;
			}
			const FMesResident Resident = LoadMesResident(*Disc);
			SetMenuLanguage(Language);
			INFO(MenuLanguageNames[static_cast<std::size_t>(Index)]);
			Check(Resident.Font);
		}
		SetMenuLanguage(EMenuLanguage::English);
	}
}
