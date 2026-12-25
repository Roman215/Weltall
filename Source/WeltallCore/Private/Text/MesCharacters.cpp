#include "Text/MesCharacters.h"

#include "Text/JapaneseCharacters.h"
#include "Text/MesGlyphs.h"

#include <algorithm>
#include <array>

namespace Weltall
{
	namespace
	{
		constexpr uint8 SecondPage = 0xFE;
		/** The full-width symbols from 61h to 92h; empty for the buttons (marks of their own) and the two kept twice. */
		constexpr std::array<std::string_view, 0x32> Symbols = {
			"０", "１", "２", "３", "４", "５", "６", "７", "８", "９", "％", "＆", "☆", "", "", "", "※", "→", "←", "↑", "↓", "．", "：", "‐",
			"／", "‥", "“", "」", "＋", "－", "", "＜", "＞", "", "", "『", "』", "＃", "、", "。", "・", "？", "！", "＿", "～", "…", "”", "（",
			"）", "「",
		};
		constexpr uint8 FirstSymbol = 0x61;
		/** Hiragana from ぁ (U+3041) to ん, codes 93h to E5h. */
		constexpr uint8 FirstHiragana = 0x93;
		constexpr uint32 HiraganaStart = 0x3041;
		constexpr uint32 HiraganaCount = 0x53;
		/** Katakana from ァ (U+30A1) to ワ, then ヲ ン ヴ ヵ ヶ ー (the font lacks ヰ and ヱ): codes E6h to FDh, then FE 00 on. */
		constexpr uint8 FirstKatakana = 0xE6;
		constexpr uint32 KatakanaStart = 0x30A1;
		constexpr uint32 KatakanaRun = 0x30EF - KatakanaStart + 1;
		constexpr std::array<uint32, 6> KatakanaAfter = {0x30F2, 0x30F3, 0x30F4, 0x30F5, 0x30F6, 0x30FC};
		constexpr uint32 FirstPageKatakana = 0xFE - FirstKatakana;

		std::string Utf8(uint32 Point)
		{
			std::string Text;
			if (Point < 0x80)
			{
				Text.push_back(static_cast<char>(Point));
			}
			else if (Point < 0x800)
			{
				Text.push_back(static_cast<char>(0xC0 | Point >> 6));
				Text.push_back(static_cast<char>(0x80 | (Point & 0x3F)));
			}
			else
			{
				Text.push_back(static_cast<char>(0xE0 | Point >> 12));
				Text.push_back(static_cast<char>(0x80 | (Point >> 6 & 0x3F)));
				Text.push_back(static_cast<char>(0x80 | (Point & 0x3F)));
			}
			return Text;
		}

		FMesCharacters MakePlain()
		{
			FMesCharacters Characters;
			for (int32 Character = 0x20; Character < 0x7F; ++Character)
			{
				if (const std::optional<FMesCode> Code = MesCodeOfCharacter(static_cast<char>(Character)))
				{
					Characters.Set(*Code, std::string(1, static_cast<char>(Character)));
				}
			}
			return Characters;
		}

		FMesCharacters MakeFont()
		{
			FMesCharacters Characters = MakePlain();
			for (std::size_t Symbol = 0; Symbol < Symbols.size(); ++Symbol)
			{
				if (!Symbols[Symbol].empty())
				{
					Characters.Set({0, static_cast<uint8>(FirstSymbol + Symbol)}, Symbols[Symbol]);
				}
			}
			for (uint32 Kana = 0; Kana < HiraganaCount; ++Kana)
			{
				Characters.Set({0, static_cast<uint8>(FirstHiragana + Kana)}, Utf8(HiraganaStart + Kana));
			}
			for (uint32 Kana = 0; Kana < KatakanaRun + KatakanaAfter.size(); ++Kana)
			{
				const uint32 Point = Kana < KatakanaRun ? KatakanaStart + Kana : KatakanaAfter[Kana - KatakanaRun];
				const FMesCode Code = Kana < FirstPageKatakana ? FMesCode{0, static_cast<uint8>(FirstKatakana + Kana)}
					: FMesCode{SecondPage, static_cast<uint8>(Kana - FirstPageKatakana)};
				Characters.Set(Code, Utf8(Point));
			}
			return Characters;
		}

		/** The Russian font's own letters, from code 93h. */
		constexpr std::string_view RussianLetters = "БГДЖИЙЛПУФЦЩШЫЭЮЯбвгжзйлмнфцчщшьыюэя";
		/** The Cyrillic letters its text types with a plain character's glyph, and that character. */
		struct FLookalike
		{
			std::string_view Letter;
			char Plain;
		};
		constexpr std::array<FLookalike, 25> Lookalikes = {{
			{"А", 'A'}, {"В", 'B'}, {"С", 'C'}, {"Е", 'E'}, {"Н", 'H'}, {"К", 'K'}, {"М", 'M'}, {"О", 'O'}, {"Р", 'P'}, {"Т", 'T'}, {"Х", 'X'}, {"З", '3'}, {"Ч", '4'},
			{"а", 'a'}, {"с", 'c'}, {"е", 'e'}, {"о", 'o'}, {"р", 'p'}, {"х", 'x'}, {"у", 'y'}, {"и", 'u'}, {"д", 'g'}, {"п", 'n'}, {"т", 'm'}, {"к", 'k'},
		}};

		std::string_view LookalikeOf(char Plain)
		{
			const auto Found = std::ranges::find(Lookalikes, Plain, &FLookalike::Plain);
			return Found != Lookalikes.end() ? Found->Letter : std::string_view();
		}

		bool IsDigit(char Character)
		{
			return Character >= '0' && Character <= '9';
		}

		bool IsLatin(char Character)
		{
			return (Character >= 'A' && Character <= 'Z') || (Character >= 'a' && Character <= 'z');
		}
	}

	std::size_t Utf8SequenceLength(std::string_view Text)
	{
		if (Text.empty())
		{
			return 0;
		}
		const uint8 Lead = static_cast<uint8>(Text.front());
		const std::size_t Length = Lead < 0x80 ? 1 : (Lead & 0xE0) == 0xC0 ? 2 : (Lead & 0xF0) == 0xE0 ? 3 : (Lead & 0xF8) == 0xF0 ? 4 : 0;
		if (Length == 0 || Length > Text.size())
		{
			return 0;
		}
		for (std::size_t Byte = 1; Byte < Length; ++Byte)
		{
			if ((static_cast<uint8>(Text[Byte]) & 0xC0) != 0x80)
			{
				return 0;
			}
		}
		return Length;
	}

	namespace
	{
		/** The buttons' marks as plain text writes them, in FMesEncoding::Buttons' order. */
		constexpr std::array<std::string_view, 4> ButtonMarks{"○", "□", "△", "×"};
	}

	FMesCharacterCode PlainCodeAt(const FMesFont& Font, std::string_view Text)
	{
		const std::size_t Length = std::max<std::size_t>(Utf8SequenceLength(Text), 1);
		std::optional<FMesCode> Code = Length == 1 ? Font.CodeOf(Text.front()) : FMesFont::AccentedCodeOf(Text.substr(0, Length));
		if (!Code && Length > 1)
		{
			const auto Mark = std::ranges::find(ButtonMarks, Text.substr(0, Length));
			if (Mark != ButtonMarks.end())
			{
				Code = Font.Encoding().Buttons[static_cast<std::size_t>(Mark - ButtonMarks.begin())];
			}
			else if (const std::optional<FMesCharacterCode> Known = FMesCharacters::Of(Font.Encoding()).CodeAt(Text))
			{
				Code = Known->Code;
			}
		}
		return {Code.value_or(*Font.CodeOf(' ')), Length};
	}

	const FMesCharacters& FMesCharacters::Plain()
	{
		static const FMesCharacters Characters = MakePlain();
		return Characters;
	}

	const FMesCharacters& FMesCharacters::Japanese()
	{
		static const FMesCharacters Characters = []
		{
			constexpr uint8 FirstCode = 0x10;
			const FMesEncoding& Encoding = FMesEncoding::Japanese();
			FMesCharacters Made;
			Made.CodesEncoding = &Encoding;
			const auto Read = [&Made, &Encoding](std::string_view Page, uint32 From) {
				for (uint32 Code = From; !Page.empty(); ++Code)
				{
					const std::string_view Character = Page.substr(0, Utf8SequenceLength(Page));
					const FMesCode Glyph{static_cast<uint8>(Code >> 8), static_cast<uint8>(Code)};
					if (!Made.ByCharacter.contains(std::string(Character)) && std::ranges::find(Encoding.Buttons, Glyph) == Encoding.Buttons.end())
					{
						Made.Set(Glyph, Character);
					}
					Page.remove_prefix(Character.size());
				}
			};
			Read(JapaneseCharacters::FirstPage, FirstCode);
			Read(JapaneseCharacters::LaterPages, static_cast<uint32>(Encoding.LeadByte) << 8);
			for (const char Lacking : std::string_view("Qq'"))
			{
				Made.Set(*MesCodeOfCharacter(Lacking, Encoding), std::string(1, Lacking));
			}
			return Made;
		}();
		return Characters;
	}

	const FMesCharacters& FMesCharacters::Of(const FMesEncoding& Encoding)
	{
		return Encoding.IsJapanese() ? Japanese() : Encoding.IsRussian() ? Russian() : Font();
	}

	const FMesCharacters& FMesCharacters::Russian()
	{
		static const FMesCharacters Characters = []
		{
			FMesCharacters Made = MakeFont();
			Made.CodesEncoding = &FMesEncoding::Russian();
			FMesCode Code{0, FMesEncoding::Russian().FirstLetter};
			for (std::string_view Rest = RussianLetters; !Rest.empty(); ++Code.Code)
			{
				const std::size_t Length = Utf8SequenceLength(Rest);
				Made.Set(Code, Rest.substr(0, Length));
				Rest.remove_prefix(Length);
			}
			for (const FLookalike& Letter : Lookalikes)
			{
				Made.Read(*MesCodeOfCharacter(Letter.Plain), Letter.Letter);
			}
			// The letters neither has, as its text writes them.
			for (const auto& [Lacking, Written] : {std::pair{"Ё", "Е"}, std::pair{"ё", "е"}, std::pair{"Ъ", "ь"}, std::pair{"ъ", "ь"}, std::pair{"Ь", "ь"}})
			{
				Made.Read(Made.CodeAt(Written)->Code, Lacking);
			}
			return Made;
		}();
		return Characters;
	}

	const FMesCharacters& FMesCharacters::Font()
	{
		static const FMesCharacters Characters = MakeFont();
		return Characters;
	}

	void FMesCharacters::Set(FMesCode Code, std::string_view Character)
	{
		const uint16 Wanted = Key(Code);
		if (const auto Old = ByCode.find(Wanted); Old != ByCode.end())
		{
			ByCharacter.erase(Old->second);
			ByCode.erase(Old);
		}
		if (const auto Old = ByCharacter.find(std::string(Character)); Old != ByCharacter.end())
		{
			ByCode.erase(Old->second);
			ByCharacter.erase(Old);
		}
		ByCode.emplace(Wanted, std::string(Character));
		ByCharacter.emplace(std::string(Character), Wanted);
	}

	void FMesCharacters::Read(FMesCode Code, std::string_view Character)
	{
		ByCharacter.insert_or_assign(std::string(Character), Key(Code));
	}

	std::string FMesCharacters::InItsLetters(std::string Text) const
	{
		if (!CodesEncoding->IsRussian())
		{
			return Text;
		}
		std::string Spelled;
		for (std::size_t At = 0; At < Text.size();)
		{
			if (Text[At] == '{')
			{
				const std::size_t End = std::min(Text.find('}', At), Text.size() - 1) + 1;
				Spelled.append(Text, At, End - At);
				At = End;
				continue;
			}
			// A word: letters of either alphabet and digits.
			std::size_t Past = At;
			bool bLatinOnly = false;
			while (Past < Text.size() && (IsLatin(Text[Past]) || IsDigit(Text[Past]) || (static_cast<uint8>(Text[Past]) & 0x80) != 0))
			{
				bLatinOnly = bLatinOnly || (IsLatin(Text[Past]) && LookalikeOf(Text[Past]).empty());
				++Past;
			}
			if (Past == At)
			{
				Spelled += Text[At++];
				continue;
			}
			const auto IsLetter = [&](std::size_t Place) { return Place >= At && Place < Past && !IsDigit(Text[Place]); };
			for (std::size_t Place = At; Place < Past; ++Place)
			{
				// A digit is a letter where it stands in a word, not in a number.
				const bool bNumber = IsDigit(Text[Place]) && (!(IsLetter(Place - 1) || IsLetter(Place + 1)) || (Place > At && IsDigit(Text[Place - 1]))
					|| (Place + 1 < Past && IsDigit(Text[Place + 1])));
				const std::string_view Letter = bLatinOnly || bNumber ? std::string_view() : LookalikeOf(Text[Place]);
				Spelled += Letter.empty() ? std::string_view(Text).substr(Place, 1) : Letter;
			}
			At = Past;
		}
		return Spelled;
	}

	std::string_view FMesCharacters::CharacterOf(FMesCode Code) const
	{
		const auto Found = ByCode.find(Key(Code));
		return Found != ByCode.end() ? std::string_view(Found->second) : std::string_view();
	}

	std::optional<FMesCharacterCode> FMesCharacters::CodeAt(std::string_view Text) const
	{
		const std::size_t Length = Utf8SequenceLength(Text);
		if (Length == 0)
		{
			return std::nullopt;
		}
		const auto Found = ByCharacter.find(std::string(Text.substr(0, Length)));
		if (Found == ByCharacter.end())
		{
			return std::nullopt;
		}
		return FMesCharacterCode{{static_cast<uint8>(Found->second >> 8), static_cast<uint8>(Found->second)}, Length};
	}
}
