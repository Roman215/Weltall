#include "Menu/MenuLanguage.h"
#include "Menu/OptionsText.h"
#include "Support/GameDiscs.h"
#include "Support/MenuWords.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

using namespace Weltall;

// The port's own words in the menus' languages: every text there in each, none left over from an older wording, all of
// it drawable and within its place; how a help breaks into lines; which language the menus show for a game.
namespace
{
	constexpr int32 HelpLineWidth = 0x3D * 4;

	/** Which of the header's texts: all, or the rows' and the helps', which the options screen's three lines hold. */
	enum class ETexts : uint8
	{
		All,
		Helps,
	};

	/** The texts between quotes in the header the port's words stand in, those side by side joined. */
	std::set<std::string> WrittenTexts(ETexts Which = ETexts::All)
	{
		std::ifstream File(std::filesystem::path(WELTALL_CORE_SOURCE_DIR) / "Public" / "Menu" / "OptionsText.h", std::ios::binary);
		REQUIRE(File);
		const std::string Source{std::istreambuf_iterator<char>(File), {}};
		std::set<std::string> Texts;
		std::string Text;
		bool bOpen = false;
		bool bHelps = false;
		const auto Close = [&]
		{
			if (bOpen && (Which == ETexts::All || bHelps))
			{
				Texts.insert(Text);
			}
			Text.clear();
			bOpen = false;
		};
		for (std::size_t At = 0; At < Source.size(); ++At)
		{
			if (Source.compare(At, 2, "/*") == 0)
			{
				At = Source.find("*/", At) + 1;
			}
			else if (Source.compare(At, 2, "//") == 0 || Source.compare(At, 8, "#include") == 0)
			{
				At = Source.find('\n', At);
			}
			else if (Source.compare(At, 17, "inline constexpr ") == 0)
			{
				Close();
				const std::string Declared = Source.substr(At, Source.find_first_of("{=;", At) - At);
				bHelps = Declared.find("FHelp") != std::string::npos || Declared.find("FRow") != std::string::npos;
			}
			else if (Source[At] == '"')
			{
				bOpen = true;
				for (++At; Source[At] != '"'; ++At)
				{
					if (Source[At] != '\\')
					{
						Text += Source[At];
						continue;
					}
					++At;
					Text += Source[At] == 'n' ? '\n' : Source[At];
				}
			}
			else if (std::isspace(static_cast<unsigned char>(Source[At])) == 0)
			{
				Close();
			}
		}
		return Texts;
	}

	/** Texts of the header that are the same in every language, and the English one that stands beside a key of its own. */
	const std::set<std::string> Untranslated{"", "English", "Weltall {}", "{} s", "{} x {}", "{} fps", "{} / {}", "{}%", "{}: {}"};

	int32 CountOf(std::string_view Text, std::string_view Part)
	{
		int32 Count = 0;
		for (std::size_t At = Text.find(Part); At != std::string_view::npos; At = Text.find(Part, At + Part.size()))
		{
			++Count;
		}
		return Count;
	}

	constexpr std::array<EMenuLanguage, 7> Translated{EMenuLanguage::French, EMenuLanguage::Italian, EMenuLanguage::Spanish, EMenuLanguage::Portuguese,
		EMenuLanguage::Japanese, EMenuLanguage::Russian, EMenuLanguage::German};

	/** Text itself, or each of its forms where it counts something in a language with several (OptionsText::Counted). */
	std::vector<std::string_view> FormsOf(std::string_view Text)
	{
		std::vector<std::string_view> Forms;
		for (std::size_t Bar = Text.find('|'); Bar != std::string_view::npos; Bar = Text.find('|'))
		{
			Forms.push_back(Text.substr(0, Bar));
			Text.remove_prefix(Bar + 1);
		}
		Forms.push_back(Text);
		return Forms;
	}
}

TEST_CASE("Every text of the port's is there in each language, and none of an older wording", "[Menu][Language]")
{
	std::set<std::string> Written = WrittenTexts();
	for (const std::string& Text : Untranslated)
	{
		CHECK(Written.erase(Text) == 1);
	}
	REQUIRE(Written.size() > 700);
	for (const EMenuLanguage Language : Translated)
	{
		INFO(MenuLanguageNames[static_cast<std::size_t>(Language)]);
		std::set<std::string> Keys;
		for (const FTranslation& Text : MenuTranslations(Language))
		{
			INFO(Text.Key);
			CHECK(Keys.insert(std::string(Text.Key)).second);
			CHECK_FALSE(Text.Text.empty());
			// What the game fills in, all of it and in the same order.
			for (const std::string_view Form : FormsOf(Text.Text))
			{
				CHECK(CountOf(Form, "{}") == CountOf(Text.Key, "{}"));
			}
		}
		std::vector<std::string> Missing;
		std::set_difference(Written.begin(), Written.end(), Keys.begin(), Keys.end(), std::back_inserter(Missing));
		CHECK(Missing == std::vector<std::string>{});
		std::vector<std::string> Stale;
		std::set_difference(Keys.begin(), Keys.end(), Written.begin(), Written.end(), std::back_inserter(Stale));
		CHECK(Stale == std::vector<std::string>{});
	}
}

TEST_CASE("Every text of each language can be drawn with its game's font", "[Menu][Language][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	Testing::InEachMenuLanguage([](const FMesFont& Font)
	{
		for (const FTranslation& Text : MenuTranslations(MenuLanguage()))
		{
			// A figure in each place the game fills in; what else goes there is tried in its page's own test.
			for (const std::string_view Form : FormsOf(Text.Text))
			{
				for (const std::string& Line : OptionsText::BreakLines(OptionsText::Fill(Form, {"8", "8", "8", "8"})))
				{
					INFO(Text.Key);
					CHECK(Testing::WordsWidth(Font, Line) <= HelpLineWidth);
				}
			}
		}
	});
	SUCCEED();
}

TEST_CASE("No help is longer than its three lines in any language", "[Menu][Language]")
{
	const std::set<std::string> Helps = WrittenTexts(ETexts::Helps);
	REQUIRE(Helps.size() > 400);
	const auto CheckLines = [](std::string_view Text)
	{
		for (const std::string_view Form : FormsOf(Text))
		{
			INFO(Form);
			CHECK(OptionsText::BreakLines(OptionsText::Fill(Form, {"8", "8", "8", "8"})).size() <= 3);
		}
	};
	for (const std::string& Text : Helps)
	{
		CheckLines(Text);
	}
	for (const EMenuLanguage Language : Translated)
	{
		INFO(MenuLanguageNames[static_cast<std::size_t>(Language)]);
		for (const FTranslation& Text : MenuTranslations(Language))
		{
			if (Helps.contains(std::string(Text.Key)))
			{
				CheckLines(Text.Text);
			}
		}
	}
}

TEST_CASE("A help the game fills in keeps to its three lines in every language", "[Menu][Language]")
{
	namespace Modding = OptionsText::Modding;
	namespace Saves = OptionsText::Saves;
	const std::string Name = std::string(28, 'W') + "..";
	const auto Lines = [](const OptionsText::FHelp& Help, std::initializer_list<std::string_view> Values)
	{
		INFO(Help.English);
		CHECK(OptionsText::BreakLines(OptionsText::Fill(Help.Shown(), Values)).size() <= 3);
	};
	for (int32 Index = 0; Index < MenuLanguageCount; ++Index)
	{
		SetMenuLanguage(static_cast<EMenuLanguage>(Index));
		INFO(MenuLanguageNames[static_cast<std::size_t>(Index)]);
		const std::string Files = OptionsText::Counted(Saves::OneFile, Saves::ManyFiles, 888);
		const std::string Card = OptionsText::Fill(Saves::Card, {"8"});
		Lines(Modding::PerfectWorks.Help, {"0.11.10"});
		Lines(Modding::PerfectWorksPicked, {"0.11.10"});
		Lines(Modding::ExpansionHelp, {Name, Name});
		Lines(Modding::ForAnotherDiscHelp, {Name, Files});
		Lines(Modding::Extracting, {Name, "100"});
		Lines(Modding::Scanning, {Name, "88888"});
		Lines(Modding::PerfectWorksAdded, {" 0.11.10"});
		Lines(Modding::PerfectWorksNext, {" 0.11.10"});
		// The rows cut the name of what was added by one letter, for the full stop after it.
		const std::string AddedName = std::string(27, 'W') + "..";
		Lines(Modding::FoldersAdded, {Files, AddedName});
		Lines(Modding::TexturesAdded, {AddedName});
		Lines(Modding::MusicAdded, {AddedName});
		for (const OptionsText::FHelp& Help : {Modding::UnplayableHelp, Modding::UnchangedHelp, Modding::MakeShareable.Help, Modding::MakeShareableDone, Modding::RemoveAsked,
				 Modding::RemovedOnRestart, Modding::ReplacedOnRestart})
		{
			Lines(Help, {Name});
		}
		Lines(Modding::Removed, {std::string(19, 'W') + ".."});
		Lines(OptionsText::SecondDisc::ExtendedNamed, {std::string(20, 'W') + ".."});
		Lines(Saves::OverwriteHelp, {Card, "No.01 No.02 No.03 No.04 +11"});
		Lines(Saves::OverwriteAsked, {Card, "No.01 No.02 No.03 No.04 +11"});
		Lines(Saves::SaveHelp, {"No.15", "99:59:59"});
		Lines(Saves::Copied, {OptionsText::Counted(Saves::OneSave, Saves::ManySaves, 15), Card});
		Lines(Saves::Exported, {Card});
		Lines(Saves::Copying, {"12", "12", Name, "100"});
		Lines(Saves::ScanningDiscs, {Name, "88888"});
		Lines(Saves::DiscsCopied, {Files});
		Lines(Saves::BackedUp, {Files});
		Lines(Saves::Restored, {Files});
		Lines(Saves::CardSaved, {"Card 8.mcr"});
		namespace Achievements = OptionsText::Achievements;
		Lines(Achievements::SignOut.Help, {std::string(20, 'W')});
		for (const OptionsText::FHelp& Help : {Achievements::Name.Help, Achievements::Password.Help, Achievements::SignIn.Help, Achievements::RefusedHelp,
				 Achievements::ExpiredHelp, Achievements::UnreachableHelp, Achievements::List.Help, Achievements::OfflineHelp, Achievements::NotSupportedHelp,
				 Achievements::Messages.Help, Achievements::Sound.Help, Achievements::SignOutAsked})
		{
			Lines(Help, {});
		}
		for (const OptionsText::FHelp& Help : Saves::Failures)
		{
			Lines(Help, {Name});
		}
	}
	SetMenuLanguage(EMenuLanguage::English);
}

TEST_CASE("A help breaks between words, and Japanese between characters but for the marks that close or open", "[Menu][Language]")
{
	using OptionsText::BreakLines;
	using FLines = std::vector<std::string>;
	CHECK(BreakLines("").empty());
	CHECK(BreakLines("One line.") == FLines{"One line."});
	CHECK(BreakLines("First\nSecond") == FLines{"First", "Second"});
	// Thirty letters fill a line; the word that would pass it goes to the next, the space between left out.
	CHECK(BreakLines("123456789 123456789 1234567890 next") == FLines{"123456789 123456789 1234567890", "next"});
	CHECK(BreakLines("123456789 123456789 12345678901") == FLines{"123456789 123456789", "12345678901"});
	// An accented letter is as wide as a plain one.
	CHECK(BreakLines("éééééééééé éééééééé éééééééééé é") == FLines{"éééééééééé éééééééé éééééééééé", "é"});
	// A word longer than a line breaks where it has to.
	CHECK(BreakLines(std::string(40, 'W')) == FLines{std::string(30, 'W'), std::string(10, 'W')});
	// A space that keeps two words together (French before a mark).
	CHECK(BreakLines("123456789 123456789 12345678 !") == FLines{"123456789 123456789 12345678 !"});
	CHECK(BreakLines("123456789 123456789 1234567890\xC2\xA0!") == FLines{"123456789 123456789", "1234567890\xC2\xA0!"});
	// Twenty kana fill a line; a full stop never begins the next, nor does an opening quote end one.
	std::string Twenty;
	for (int32 Count = 0; Count < 20; ++Count)
	{
		Twenty += "あ";
	}
	CHECK(BreakLines(Twenty + "い") == FLines{Twenty, "い"});
	const std::string Nineteen = Twenty.substr(3);
	CHECK(BreakLines(Twenty + "。") == FLines{Nineteen, "あ。"});
	CHECK(BreakLines(Nineteen + "「い」") == FLines{Nineteen, "「い」"});
	// Between Japanese words rather than inside one, unless that takes more than three lines.
	CHECK(BreakLines("自動は、ウインドウや画面の形に合わせます。") == FLines{"自動は、ウインドウや画面の形に", "合わせます。"});
	std::string Four;
	for (int32 Count = 0; Count < 4; ++Count)
	{
		Four += "漢漢漢漢漢漢漢漢漢漢漢漢漢あ";
	}
	CHECK(BreakLines(Four).size() == 3);
}

TEST_CASE("A name is cut or broken by whole characters", "[Menu][Language]")
{
	CHECK(OptionsText::Shorten("Xenogears", 9) == "Xenogears");
	CHECK(OptionsText::Shorten("Xenogears", 8) == "Xenoge..");
	CHECK(OptionsText::Shorten("Éééééé", 5) == "Ééé..");
	CHECK(OptionsText::Shorten("ゼノギアス", 8) == "ゼノギアス");
	CHECK(OptionsText::Shorten("ゼノギアス", 6) == "ゼノ..");
	const OptionsText::FHelpLines Lines = OptionsText::BreakName(std::string(29, 'a') + "éé" + std::string(100, 'b'));
	CHECK(Lines[0] == std::string(29, 'a') + "é");
	CHECK(Lines[1] == "é" + std::string(29, 'b'));
	CHECK(Lines[2] == std::string(28, 'b') + "..");
}

TEST_CASE("What is counted takes the word its number asks for: one of two, or in Russian one of three", "[Menu][Language]")
{
	namespace Saves = OptionsText::Saves;
	const auto Files = [](int32 Count) { return OptionsText::Counted(Saves::OneFile, Saves::ManyFiles, Count); };
	CHECK(Files(0) == "0 files");
	CHECK(Files(1) == "1 file");
	CHECK(Files(2) == "2 files");
	CHECK(Files(21) == "21 files");
	SetMenuLanguage(EMenuLanguage::Russian);
	CHECK(Files(0) == "0 файлов");
	CHECK(Files(1) == "1 файл");
	CHECK(Files(2) == "2 файла");
	CHECK(Files(4) == "4 файла");
	CHECK(Files(5) == "5 файлов");
	CHECK(Files(11) == "11 файлов");
	CHECK(Files(12) == "12 файлов");
	CHECK(Files(21) == "21 файл");
	CHECK(Files(22) == "22 файла");
	CHECK(Files(111) == "111 файлов");
	CHECK(OptionsText::Counted(Saves::OneSave, Saves::ManySaves, 3) == "3 сохранения");
	SetMenuLanguage(EMenuLanguage::English);
}

TEST_CASE("The menus are in the language chosen, or the game's own where the port has it", "[Menu][Language]")
{
	using enum EMenuLanguageChoice;
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::English) == EMenuLanguage::English);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::Automatic) == EMenuLanguage::English);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::Other) == EMenuLanguage::English);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::Japanese) == EMenuLanguage::Japanese);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::French) == EMenuLanguage::French);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::Italian) == EMenuLanguage::Italian);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::Spanish) == EMenuLanguage::Spanish);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::Portuguese) == EMenuLanguage::Portuguese);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::Russian) == EMenuLanguage::Russian);
	CHECK(ShownMenuLanguage(Automatic, EDiscLanguage::German) == EMenuLanguage::German);
	CHECK(ShownMenuLanguage(English, EDiscLanguage::Japanese) == EMenuLanguage::English);
	CHECK(ShownMenuLanguage(French, EDiscLanguage::Japanese) == EMenuLanguage::French);
	// Only the Japanese release's font has Japanese: chosen before the game was changed, it gives way to the game's own.
	CHECK(ShownMenuLanguage(Japanese, EDiscLanguage::Japanese) == EMenuLanguage::Japanese);
	CHECK(ShownMenuLanguage(Japanese, EDiscLanguage::Spanish) == EMenuLanguage::Spanish);
	// So does Russian: its letters are in its translation's font alone.
	CHECK(ShownMenuLanguage(Russian, EDiscLanguage::Russian) == EMenuLanguage::Russian);
	CHECK(ShownMenuLanguage(Russian, EDiscLanguage::English) == EMenuLanguage::English);
	CHECK(ShownMenuLanguage(Russian, EDiscLanguage::Japanese) == EMenuLanguage::Japanese);

	SetMenuLanguage(EMenuLanguage::Spanish);
	CHECK(std::string_view(OptionsText::Titles::Options) == "Opciones");
	SetMenuLanguage(EMenuLanguage::English);
	CHECK(std::string_view(OptionsText::Titles::Options) == "Options");
}
