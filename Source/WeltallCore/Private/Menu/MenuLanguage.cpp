#include "Menu/MenuLanguage.h"

#include "Menu/Languages/MenuTexts.h"

#include <algorithm>
#include <atomic>
#include <unordered_map>
#include <utility>

namespace Weltall
{
	namespace
	{
		std::atomic<EMenuLanguage> Shown{EMenuLanguage::English};

		using FTexts = std::unordered_map<std::string_view, std::string_view>;

		/** Language's texts by their keys. */
		const FTexts& TextsOf(EMenuLanguage Language)
		{
			static const std::array<FTexts, MenuLanguageCount> All = []
			{
				std::array<FTexts, MenuLanguageCount> Made;
				for (int32 Index = 0; Index < MenuLanguageCount; ++Index)
				{
					for (const FTranslation& Text : MenuTranslations(static_cast<EMenuLanguage>(Index)))
					{
						Made[static_cast<std::size_t>(Index)].emplace(Text.Key, Text.Text);
					}
				}
				return Made;
			}();
			return All[static_cast<std::size_t>(Language)];
		}

		constexpr std::string_view Closing = "、。」』）？！：ーぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮ…,.)!?:%";
		constexpr std::string_view Opening = "「『（(";

		struct FCharacter
		{
			std::string_view Bytes;
			char32_t Code = 0;

			/** In the message font's 4-pixel units: a letter takes 2, a kana, a kanji or a full-width mark 3. */
			int32 Width() const { return Code >= 0x3000 || (Code >= 0x2010 && Code < 0x2700) ? 3 : 2; }
			bool IsIdeograph() const { return Code >= 0x3000; }
			bool IsHiragana() const { return Code >= 0x3041 && Code <= 0x3096; }
			bool IsIn(std::string_view Marks) const { return Marks.find(Bytes) != std::string_view::npos; }
		};

		std::vector<FCharacter> CharactersOf(std::string_view Text)
		{
			std::vector<FCharacter> Characters;
			for (std::size_t At = 0; At < Text.size();)
			{
				const uint8 First = static_cast<uint8>(Text[At]);
				std::size_t Length = First >= 0xF0 ? 4 : First >= 0xE0 ? 3 : First >= 0xC0 ? 2 : 1;
				Length = std::min(Length, Text.size() - At);
				char32_t Code = Length == 1 ? First : First & (0x7Fu >> Length);
				for (std::size_t Byte = 1; Byte < Length; ++Byte)
				{
					Code = Code << 6 | (static_cast<uint8>(Text[At + Byte]) & 0x3Fu);
				}
				Characters.push_back({Text.substr(At, Length), Code});
				At += Length;
			}
			return Characters;
		}

		/** Where a line may end in a language written without spaces: after a word, as far as its characters tell, or anywhere the marks allow. */
		enum class EBreaks : uint8 { Words, Characters };

		/** Whether a line may end after Before and the next begin with After. */
		bool BreaksBetween(const FCharacter& Before, const FCharacter& After, EBreaks Breaks)
		{
			if (Before.Code == ' ')
			{
				return true;
			}
			if (After.Code == ' ' || (!Before.IsIdeograph() && !After.IsIdeograph()) || After.IsIn(Closing) || Before.IsIn(Opening))
			{
				return false;
			}
			// A Japanese word mostly begins with a kanji, a katakana or a letter and ends in hiragana, its endings and particles.
			constexpr std::string_view EndsWord = "、。」』）？！…";
			constexpr std::string_view Honorific = "おご";
			return Breaks == EBreaks::Characters || Before.IsIn(EndsWord) || (Before.IsHiragana() && !Before.IsIn(Honorific) && !After.IsHiragana());
		}

		/** Paragraph's lines of LineWidth, added to Lines; false for a word wider than a line, broken where it has to be. */
		bool BreakParagraph(std::string_view Paragraph, int32 LineWidth, EBreaks Breaks, std::vector<std::string>& Lines)
		{
			const std::vector<FCharacter> Characters = CharactersOf(Paragraph);
			bool bWhole = true;
			std::string Line;
			int32 Width = 0;
			const auto End = [&]
			{
				Line.erase(Line.find_last_not_of(' ') + 1);
				Lines.push_back(std::exchange(Line, {}));
				Width = 0;
			};
			for (std::size_t First = 0; First < Characters.size();)
			{
				std::size_t Past = First;
				int32 Wide = 0;
				int32 Solid = 0;
				do
				{
					Wide += Characters[Past].Width();
					Solid = Characters[Past].Code == ' ' ? Solid : Wide;
					++Past;
				} while (Past < Characters.size() && !BreaksBetween(Characters[Past - 1], Characters[Past], Breaks));
				if (Width > 0 && Width + Solid > LineWidth)
				{
					End();
				}
				for (; First < Past; ++First)
				{
					const int32 One = Characters[First].Width();
					if (Characters[First].Code != ' ' && Width + One > LineWidth)
					{
						// A word wider than a line of its own.
						End();
						bWhole = false;
					}
					Line += Characters[First].Bytes;
					Width += One;
				}
			}
			End();
			return bWhole;
		}
	}

	bool ShowsMenuLanguage(EMenuLanguage Language, EDiscLanguage Game)
	{
		return (Language != EMenuLanguage::Japanese || Game == EDiscLanguage::Japanese) && (Language != EMenuLanguage::Russian || Game == EDiscLanguage::Russian);
	}

	EMenuLanguage ShownMenuLanguage(EMenuLanguageChoice Choice, EDiscLanguage Game)
	{
		if (Choice != EMenuLanguageChoice::Automatic)
		{
			const EMenuLanguage Chosen = static_cast<EMenuLanguage>(static_cast<uint8>(Choice) - 1);
			if (ShowsMenuLanguage(Chosen, Game))
			{
				return Chosen;
			}
		}
		switch (Game)
		{
		case EDiscLanguage::Japanese:
			return EMenuLanguage::Japanese;
		case EDiscLanguage::French:
			return EMenuLanguage::French;
		case EDiscLanguage::Italian:
			return EMenuLanguage::Italian;
		case EDiscLanguage::Spanish:
			return EMenuLanguage::Spanish;
		case EDiscLanguage::Portuguese:
			return EMenuLanguage::Portuguese;
		case EDiscLanguage::Russian:
			return EMenuLanguage::Russian;
		case EDiscLanguage::German:
			return EMenuLanguage::German;
		case EDiscLanguage::Automatic:
		case EDiscLanguage::English:
		case EDiscLanguage::Other:
			break;
		}
		return EMenuLanguage::English;
	}

	void SetMenuLanguage(EMenuLanguage Language)
	{
		Shown.store(Language, std::memory_order_relaxed);
	}

	EMenuLanguage MenuLanguage()
	{
		return Shown.load(std::memory_order_relaxed);
	}

	std::span<const FTranslation> MenuTranslations(EMenuLanguage Language)
	{
		switch (Language)
		{
		case EMenuLanguage::French:
			return MenuTexts::French();
		case EMenuLanguage::Italian:
			return MenuTexts::Italian();
		case EMenuLanguage::Spanish:
			return MenuTexts::Spanish();
		case EMenuLanguage::Portuguese:
			return MenuTexts::Portuguese();
		case EMenuLanguage::Japanese:
			return MenuTexts::Japanese();
		case EMenuLanguage::Russian:
			return MenuTexts::Russian();
		case EMenuLanguage::German:
			return MenuTexts::German();
		case EMenuLanguage::English:
			break;
		}
		return {};
	}

	std::string_view InMenuLanguage(std::string_view Key, std::string_view English)
	{
		const EMenuLanguage Language = MenuLanguage();
		if (Language == EMenuLanguage::English)
		{
			return English;
		}
		const FTexts& Texts = TextsOf(Language);
		const auto Found = Texts.find(Key);
		return Found != Texts.end() ? Found->second : English;
	}

	namespace OptionsText
	{
		std::vector<std::string> BreakLines(std::string_view Text, int32 Width)
		{
			std::vector<std::string> Lines;
			if (Text.empty())
			{
				return Lines;
			}
			const auto Break = [&](EBreaks Breaks)
			{
				Lines.clear();
				bool bWhole = true;
				for (std::size_t At = 0; At <= Text.size();)
				{
					const std::size_t End = std::min(Text.find('\n', At), Text.size());
					bWhole = BreakParagraph(Text.substr(At, End - At), Width, Breaks, Lines) && bWhole;
					At = End + 1;
				}
				return bWhole;
			};
			if (!Break(EBreaks::Words) || Lines.size() > std::tuple_size_v<FHelpLines>)
			{
				Break(EBreaks::Characters);
			}
			return Lines;
		}

		std::string Shorten(std::string_view Name, int32 Letters)
		{
			constexpr int32 LetterWidth = 2;
			const std::vector<FCharacter> Characters = CharactersOf(Name);
			int32 Whole = 0;
			std::string Cut;
			for (const FCharacter& Character : Characters)
			{
				Whole += Character.Width();
				if (Whole <= (Letters - 2) * LetterWidth)
				{
					Cut += Character.Bytes;
				}
			}
			return Whole <= Letters * LetterWidth ? std::string(Name) : Cut + "..";
		}

		FHelpLines BreakName(std::string_view Name)
		{
			constexpr int32 LineLetters = 30;
			FHelpLines Lines;
			std::size_t Line = 0;
			std::size_t Start = 0;
			int32 Width = 0;
			std::size_t At = 0;
			for (const FCharacter& Character : CharactersOf(Name))
			{
				if (Line + 1 < Lines.size() && Width + Character.Width() > LineLetters * 2)
				{
					Lines[Line++] = Name.substr(Start, At - Start);
					Start = At;
					Width = 0;
				}
				Width += Character.Width();
				At += Character.Bytes.size();
			}
			Lines[Line] = Shorten(Name.substr(Start), LineLetters);
			return Lines;
		}

		std::string Fill(std::string_view Text, std::initializer_list<std::string_view> Values)
		{
			std::string Filled;
			std::size_t At = 0;
			for (const std::string_view Value : Values)
			{
				const std::size_t Hole = Text.find("{}", At);
				if (Hole == std::string_view::npos)
				{
					break;
				}
				Filled += Text.substr(At, Hole - At);
				Filled += Value;
				At = Hole + 2;
			}
			Filled += Text.substr(At);
			return Filled;
		}

		std::string Counted(const FWords& One, const FWords& Many, int32 Count)
		{
			if (Count == 1)
			{
				return std::string(One);
			}
			std::string_view Words = Many;
			const bool bTeen = Count / 10 % 10 == 1;
			const int32 Last = Count % 10;
			const int32 Forms = bTeen || Last == 0 || Last > 4 ? 2 : Last > 1 ? 1 : 0;
			for (int32 Form = 0; Form < Forms && Words.find('|') != std::string_view::npos; ++Form)
			{
				Words.remove_prefix(Words.find('|') + 1);
			}
			return Fill(Words.substr(0, Words.find('|')), {std::to_string(Count)});
		}

		FHelpLines Fill(const FHelp& Help, std::initializer_list<std::string_view> Values)
		{
			FHelpLines Lines;
			std::vector<std::string> Broken = BreakLines(Fill(Help.Shown(), Values));
			for (std::size_t Line = 0; Line < std::min(Broken.size(), Lines.size()); ++Line)
			{
				Lines[Line] = std::move(Broken[Line]);
			}
			return Lines;
		}
	}
}
