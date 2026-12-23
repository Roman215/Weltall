#include "Text/MesButtonWords.h"

#include "Text/MesGlyphs.h"
#include "Text/MesText.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>

namespace Weltall
{
	namespace
	{
		struct FButtonName
		{
			std::string_view Name;
			EPadButton Button;
			bool bDirections = false;
		};

		constexpr std::array<FButtonName, 7> ButtonNames{{
			{"L1", EPadButton::L1},
			{"L2", EPadButton::L2},
			{"R1", EPadButton::R1},
			{"R2", EPadButton::R2},
			{"Start", EPadButton::Start},
			{"Select", EPadButton::Select},
			{"Directional", EPadButton::Up, true},
		}};

		/** A glyph that is no plain character: it ends a word and matches nothing. */
		constexpr char NotPlain = '\x7F';
		/** A line's end read on past (MesLineEnd): a gap between words, as a space is. */
		constexpr char LineBreak = '\n';

		/** The plain character of each code of a font's first page and of its first lead byte's, NotPlain for the others. */
		struct FPlainOfCodes
		{
			explicit FPlainOfCodes(const FMesEncoding& Encoding) : LeadByte(Encoding.LeadByte)
			{
				First.fill(NotPlain);
				Second.fill(NotPlain);
				for (int32 Character = ' '; Character < 0x7F; ++Character)
				{
					const std::optional<FMesCode> Code = MesCodeOfCharacter(static_cast<char>(Character), Encoding);
					if (Code && (Code->Lead == 0 || Code->Lead == LeadByte))
					{
						(Code->Lead == 0 ? First : Second)[Code->Code] = static_cast<char>(Character);
					}
				}
			}

			char Of(FMesCode Code) const
			{
				return Code.Lead == 0 ? First[Code.Code] : Code.Lead == LeadByte ? Second[Code.Code] : NotPlain;
			}

			uint8 LeadByte;
			std::array<char, 256> First{};
			std::array<char, 256> Second{};
		};

		const FPlainOfCodes& PlainOfCodes(const FMesEncoding& Encoding)
		{
			static const FPlainOfCodes Usa(FMesEncoding::Usa());
			static const FPlainOfCodes Japanese(FMesEncoding::Japanese());
			return Encoding.IsJapanese() ? Japanese : Usa;
		}

		/** A button as the Japanese text names it, in its glyphs. */
		struct FJapaneseName
		{
			std::vector<FMesCode> Name;
			EPadButton Button = EPadButton::Select;
			bool bDirections = false;
		};

		std::vector<FMesCode> JapaneseGlyphs(std::string_view Text)
		{
			return MesGlyphsOfCodes(MesCodesOfText(Text, FMesCharacters::Japanese()).value_or(std::vector<uint8>{0}), FMesEncoding::Japanese());
		}

		const std::vector<FJapaneseName>& JapaneseNames()
		{
			static const std::vector<FJapaneseName> Names{
				{JapaneseGlyphs("Ｌ１"), EPadButton::L1}, {JapaneseGlyphs("Ｌ２"), EPadButton::L2},
				{JapaneseGlyphs("Ｒ１"), EPadButton::R1}, {JapaneseGlyphs("Ｒ２"), EPadButton::R2},
				{JapaneseGlyphs("ＳＴＡＲＴ"), EPadButton::Start}, {JapaneseGlyphs("スタート"), EPadButton::Start},
				{JapaneseGlyphs("ＳＥＬＥＣＴ"), EPadButton::Select}, {JapaneseGlyphs("セレクト"), EPadButton::Select},
				{JapaneseGlyphs("方向"), EPadButton::Up, true},
			};
			return Names;
		}

		bool Reads(std::span<const FMesPlacedGlyph> Glyphs, std::size_t At, std::span<const FMesCode> Text)
		{
			return At + Text.size() <= Glyphs.size()
				&& std::equal(Text.begin(), Text.end(), Glyphs.begin() + static_cast<std::ptrdiff_t>(At), [](FMesCode Code, const FMesPlacedGlyph& Glyph) { return Glyph.Code == Code; });
		}

		void FindJapaneseNames(std::span<const FMesPlacedGlyph> Glyphs, std::vector<FMesButtonWord>& Out)
		{
			static const std::vector<FMesCode> Button = JapaneseGlyphs("ボタン");
			static const std::vector<FMesCode> Key = JapaneseGlyphs("キー");
			for (std::size_t At = 0; At < Glyphs.size(); ++At)
			{
				for (const FJapaneseName& Name : JapaneseNames())
				{
					const std::size_t After = At + Name.Name.size();
					if (Reads(Glyphs, At, Name.Name) && (Reads(Glyphs, After, Button) || Reads(Glyphs, After, Key)))
					{
						Out.push_back({At, Name.Name.size(), Glyphs[After].XUnits, Name.Button, Name.bDirections});
						At = After - 1;
						break;
					}
				}
			}
		}

		bool IsWordCharacter(char Character)
		{
			return std::isalnum(static_cast<unsigned char>(Character)) != 0;
		}

		/** The name of ButtonNames at At of Plain as a whole word, or none. */
		const FButtonName* NameAt(std::string_view Plain, std::size_t At)
		{
			if (At > 0 && IsWordCharacter(Plain[At - 1]))
			{
				return nullptr;
			}
			for (const FButtonName& Name : ButtonNames)
			{
				const std::size_t End = At + Name.Name.size();
				if (Plain.substr(At, Name.Name.size()) == Name.Name && (End == Plain.size() || !IsWordCharacter(Plain[End])))
				{
					return &Name;
				}
			}
			return nullptr;
		}

		/** The end of the gap of spaces and line ends from From of Plain: From itself where there is none. */
		std::size_t AfterGap(std::string_view Plain, std::size_t From)
		{
			while (From < Plain.size() && (Plain[From] == ' ' || Plain[From] == LineBreak))
			{
				++From;
			}
			return From;
		}

		/** Whether a gap from At of Plain is followed by "button" or "buttons", in either case, as a whole word. */
		bool IsButtonWord(std::string_view Plain, std::size_t At)
		{
			constexpr std::string_view Word = "button";
			const std::size_t From = AfterGap(Plain, At);
			if (From == At || Plain.size() - From < Word.size())
			{
				return false;
			}
			for (std::size_t Letter = 0; Letter < Word.size(); ++Letter)
			{
				if (std::tolower(static_cast<unsigned char>(Plain[From + Letter])) != Word[Letter])
				{
					return false;
				}
			}
			const std::size_t End = From + Word.size();
			return End == Plain.size() || !IsWordCharacter(Plain[End]) || (Plain[End] == 's' && (End + 1 == Plain.size() || !IsWordCharacter(Plain[End + 1])));
		}

		/**
		 * Whether the name at At of Plain, Length long, is followed by "button(s)", or by "and" another name and those;
		 * the gaps between the words may cross a line's end.
		 */
		bool NamesAButton(std::string_view Plain, std::size_t At, std::size_t Length)
		{
			const std::size_t After = At + Length;
			if (IsButtonWord(Plain, After))
			{
				return true;
			}
			constexpr std::string_view And = "and";
			const std::size_t AndAt = AfterGap(Plain, After);
			if (AndAt == After || Plain.substr(AndAt, And.size()) != And)
			{
				return false;
			}
			const std::size_t Next = AfterGap(Plain, AndAt + And.size());
			const FButtonName* Other = Next != AndAt + And.size() ? NameAt(Plain, Next) : nullptr;
			return Other != nullptr && IsButtonWord(Plain, Next + Other->Name.size());
		}
	}

	void FindMesButtonWords(std::span<const FMesPlacedGlyph> Glyphs, std::vector<FMesButtonWord>& Out, const FMesEncoding& Encoding)
	{
		Out.clear();
		if (Encoding.IsJapanese())
		{
			FindJapaneseNames(Glyphs, Out);
		}
		const FPlainOfCodes& Plains = PlainOfCodes(Encoding);
		std::string Plain(Glyphs.size(), NotPlain);
		for (std::size_t Index = 0; Index < Glyphs.size(); ++Index)
		{
			if (Glyphs[Index].Code == MesLineEnd)
			{
				Plain[Index] = LineBreak;
			}
			else
			{
				Plain[Index] = Plains.Of(Glyphs[Index].Code);
			}
		}
		for (std::size_t At = 0; At < Plain.size(); ++At)
		{
			const FButtonName* Name = NameAt(Plain, At);
			if (Name == nullptr || !NamesAButton(Plain, At, Name->Name.size()))
			{
				continue;
			}
			// The name ends where the space after it starts.
			const std::size_t After = At + Name->Name.size();
			Out.push_back({At, Name->Name.size(), Glyphs[After].XUnits, Name->Button, Name->bDirections});
			At = After;
		}
	}

	bool IsMesButtonGlyph(std::span<const FMesPlacedGlyph> Glyphs, std::size_t Index, const FMesEncoding& Encoding)
	{
		if (!Encoding.IsJapanese())
		{
			return true;
		}
		static const FMesCode Button = JapaneseGlyphs("ボ").front();
		static const FMesCode Of = JapaneseGlyphs("の").front();
		static const FMesCode Zero = JapaneseGlyphs("0").front();
		static const FMesCode Nine = JapaneseGlyphs("9").front();
		const auto IsShape = [&Encoding](FMesCode Code) { return std::ranges::find(Encoding.Buttons, Code) != Encoding.Buttons.end(); };
		for (std::size_t At = Index + 1; At < Glyphs.size(); ++At)
		{
			const FMesCode Code = Glyphs[At].Code;
			if (Code == Button || Code == Of || (Code.Lead == 0 && Code.Code >= Zero.Code && Code.Code <= Nine.Code))
			{
				return true;
			}
			if (Code != MesLineEnd && !IsShape(Code))
			{
				return false;
			}
		}
		return false;
	}
}
