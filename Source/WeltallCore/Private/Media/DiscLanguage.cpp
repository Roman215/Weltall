#include "Media/DiscLanguage.h"

#include "Formats/SectionContainer.h"
#include "Media/CdImage.h"
#include "Media/GameFileIndex.h"
#include "Media/Iso9660.h"
#include "Media/PsxExecutable.h"
#include "Text/MesEncoding.h"
#include "Text/MesGlyphs.h"
#include "Text/MessageTable.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace Weltall
{
	namespace
	{
		constexpr int32 MenuDirectory = 16;
		/** The Menu's second data file, and its sections with the help on items, equipment, abilities and Deathblows. */
		constexpr int32 HelpFile = 2;
		constexpr std::array<uint32, 13> HelpSections{15, 16, 21, 22, 40, 41, 42, 45, 46, 47, 48, 49, 50};

		struct FSmallWords
		{
			EDiscLanguage Language;
			std::string_view Words;
		};

		/** Words of plain letters only, each language's own among these: they come up in any help text. */
		constexpr std::array<FSmallWords, 6> SmallWords{{
			{EDiscLanguage::English, " the of to and for with from by all one your in "},
			{EDiscLanguage::French, " le les des du et pour une au aux avec dans par sur vos tous "},
			{EDiscLanguage::Italian, " il di gli della dei e per alla tutti nel che "},
			{EDiscLanguage::Spanish, " el los las y por en su sus "},
			{EDiscLanguage::Portuguese, " o os do da dos das em com um uma no na ao "},
			{EDiscLanguage::German, " der die den dem ein eine einen einem und mit von auf bei alle "},
		}};

		/** Counts the words of a text's plain letters that are among each language's small ones. */
		class FWordCount
		{
		public:
			void Add(char Letter)
			{
				if (Letter != 0)
				{
					Word += Letter;
					return;
				}
				if (Word.size() > 1)
				{
					Word += ' ';
					for (std::size_t Language = 0; Language < SmallWords.size(); ++Language)
					{
						Counts[Language] += SmallWords[Language].Words.find(Word) != std::string_view::npos ? 1 : 0;
					}
					++Words;
				}
				Word = " ";
			}

			/** The language with the most of them: one word in eighty at least, and twice as many as any other has. */
			EDiscLanguage Most() const
			{
				const auto Best = std::max_element(Counts.begin(), Counts.end());
				int32 Second = 0;
				for (auto Count = Counts.begin(); Count != Counts.end(); ++Count)
				{
					Second = Count != Best ? std::max(Second, *Count) : Second;
				}
				const bool bClear = *Best > 0 && *Best * 80 >= Words && *Best >= Second * 2;
				return bClear ? SmallWords[static_cast<std::size_t>(Best - Counts.begin())].Language : EDiscLanguage::Other;
			}

		private:
			std::string Word = " ";
			std::array<int32, SmallWords.size()> Counts{};
			int32 Words = 0;
		};

		/** What each code of the USA release's font writes: a small letter, a capital as its small one, or 0 for anything else. */
		std::array<char, 256> LettersByCode()
		{
			std::array<char, 256> Letters{};
			for (char Letter = 'a'; Letter <= 'z'; ++Letter)
			{
				for (const char Written : {Letter, static_cast<char>(Letter - 'a' + 'A')})
				{
					if (const std::optional<FMesCode> Code = MesCodeOfCharacter(Written); Code && Code->Lead == 0)
					{
						Letters[Code->Code] = Letter;
					}
				}
			}
			return Letters;
		}
	}

	EDiscLanguage LanguageOfText(const FIso9660& Disc)
	{
		const TResult<FPsxExecutable> Executable = ReadBootExecutable(Disc);
		const TResult<FGameFileIndex> Index = Executable ? FGameFileIndex::Read(*Executable) : TResult<FGameFileIndex>(MakeError("no program"));
		const FIndexRecord* Record = Index ? Index->Find(MenuDirectory, HelpFile) : nullptr;
		if (Record == nullptr)
		{
			return EDiscLanguage::Other;
		}
		if (Index->IsRussian())
		{
			return EDiscLanguage::Russian;
		}
		const TResult<std::vector<uint8>> File = ReadFileSectors(Disc.Image(), *Record);
		if (!File)
		{
			return EDiscLanguage::Other;
		}
		static const std::array<char, 256> Letters = LettersByCode();
		constexpr uint8 FirstTwoByteLead = 0xFE;
		FWordCount Count;
		for (const uint32 Section : HelpSections)
		{
			const TResult<std::vector<uint8>> Bytes = UnpackContainerSection(*File, Section);
			const TResult<FMessageTable> Table = Bytes ? FMessageTable::Parse(*Bytes) : TResult<FMessageTable>(MakeError("no section"));
			for (int32 Message = 0; Table && Message < Table->Count(); ++Message)
			{
				const std::span<const uint8> Codes = Table->String(Message);
				for (std::size_t At = 0; At < Codes.size() && Codes[At] != 0; ++At)
				{
					Count.Add(Letters[Codes[At]]);
					At += Codes[At] >= FirstTwoByteLead ? 1 : 0;
				}
				Count.Add(0);
			}
		}
		return Count.Most();
	}
}
