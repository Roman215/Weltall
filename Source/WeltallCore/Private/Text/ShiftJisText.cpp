#include "Text/ShiftJisText.h"

#include "Text/JapaneseCharacters.h"
#include "Text/JapaneseShiftJis.h"
#include "Text/MesCharacters.h"
#include "Text/MesGlyphs.h"

#include <array>
#include <unordered_map>

namespace Weltall
{
	namespace
	{
		constexpr uint16 FullWidthSpace = 0x8140;

		struct FReplaced
		{
			uint16 ShiftJis;
			std::string_view Text;
		};

		/** The chapters' titles' kanji the Japanese font has no glyph for, in kana. */
		constexpr std::array<FReplaced, 5> Lacking = {{{0x9792, "あらし"}, {0x89CC, "うた"}, {0x94EA, "ひ"}, {0x8B50, "かがや"}, {0x8B53, "き"}}};

		struct FTables
		{
			std::unordered_map<uint16, std::string> Texts;
			std::unordered_map<std::string, uint16> Characters;

			FTables()
			{
				Read(JapaneseCharacters::FirstPage, JapaneseCharacters::FirstPageShiftJis);
				Read(JapaneseCharacters::LaterPages, JapaneseCharacters::LaterPagesShiftJis);
				for (const FReplaced& Kanji : Lacking)
				{
					Texts.emplace(Kanji.ShiftJis, Kanji.Text);
				}
			}

			void Read(std::string_view Page, std::span<const uint16> ShiftJis)
			{
				for (const uint16 Character : ShiftJis)
				{
					const std::string Text(Page.substr(0, Utf8SequenceLength(Page)));
					Page.remove_prefix(Text.size());
					if (Character != 0)
					{
						Texts.emplace(Character, Text);
						Characters.emplace(Text, Character);
					}
				}
			}
		};

		const FTables& Tables()
		{
			static const FTables Made;
			return Made;
		}
	}

	std::string TextOfShiftJis(std::span<const uint8> Text)
	{
		std::size_t Length = 0;
		bool bPlain = true;
		while (Length + 1 < Text.size() && Text[Length] > 0x7F)
		{
			bPlain = bPlain && PlainOfFullWidth(Text[Length], Text[Length + 1]).has_value();
			Length += 2;
		}
		std::string Result;
		std::size_t Kept = 0;
		for (std::size_t At = 0; At < Length; At += 2)
		{
			const uint16 Character = static_cast<uint16>(Text[At] << 8 | Text[At + 1]);
			const std::optional<char> Plain = PlainOfFullWidth(Text[At], Text[At + 1]);
			const auto Found = bPlain ? Tables().Texts.end() : Tables().Texts.find(Character);
			if (Found != Tables().Texts.end())
			{
				Result += Found->second;
			}
			else
			{
				Result.push_back(Plain.value_or(' '));
			}
			if (Character != FullWidthSpace)
			{
				Kept = Result.size();
			}
		}
		Result.resize(Kept);
		return Result;
	}

	std::optional<std::vector<uint8>> ShiftJisOfText(std::string_view Text)
	{
		std::vector<uint8> Result;
		while (!Text.empty())
		{
			const std::size_t Length = Utf8SequenceLength(Text);
			if (Length == 0)
			{
				return std::nullopt;
			}
			if (const std::optional<std::array<uint8, 2>> Plain = Length == 1 ? FullWidthOfPlain(Text.front()) : std::nullopt)
			{
				Result.insert(Result.end(), Plain->begin(), Plain->end());
			}
			else
			{
				const auto Found = Tables().Characters.find(std::string(Text.substr(0, Length)));
				if (Found == Tables().Characters.end())
				{
					return std::nullopt;
				}
				Result.insert(Result.end(), {static_cast<uint8>(Found->second >> 8), static_cast<uint8>(Found->second)});
			}
			Text.remove_prefix(Length);
		}
		return Result;
	}
}
