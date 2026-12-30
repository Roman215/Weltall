#pragma once

#include "Foundation/Types.h"
#include "Media/DiscLanguage.h"

#include <array>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/** The languages the port's own words are written in. */
	enum class EMenuLanguage : uint8
	{
		English,
		French,
		Italian,
		Spanish,
		Portuguese,
		Japanese,
		Russian,
		German,
	};

	inline constexpr int32 MenuLanguageCount = 8;

	/** Each language's name in itself, in EMenuLanguage's order. */
	inline constexpr std::array<std::string_view, MenuLanguageCount> MenuLanguageNames{"English", "Français", "Italiano", "Español", "Português", "日本語", "Русский", "Deutsch"};

	/** The player's choice of the menus' language: the game's own, or one of EMenuLanguage's, in its order. */
	enum class EMenuLanguageChoice : uint8
	{
		Automatic,
		English,
		French,
		Italian,
		Spanish,
		Portuguese,
		Japanese,
		Russian,
		German,
	};

	/** Whether the menus can show Language in a game of Game's: Japanese and Russian with the discs in it alone, whose font has its characters. */
	WELTALLCORE_API bool ShowsMenuLanguage(EMenuLanguage Language, EDiscLanguage Game);

	/** The language the menus show for the player's choice in a game of Game's: its own where they can, English in another's. */
	WELTALLCORE_API EMenuLanguage ShownMenuLanguage(EMenuLanguageChoice Choice, EDiscLanguage Game);

	/** The language the port's words show in from now on: English until one is set. Any thread may ask. */
	WELTALLCORE_API void SetMenuLanguage(EMenuLanguage Language);
	WELTALLCORE_API EMenuLanguage MenuLanguage();

	/** A text of the port's in one language: Key is its English, or a name of its own where equal English means two things. */
	struct FTranslation
	{
		std::string_view Key;
		std::string_view Text;
	};

	/** Every text of the port's in Language; none for English, which the texts themselves are in. */
	WELTALLCORE_API std::span<const FTranslation> MenuTranslations(EMenuLanguage Language);

	/** English in the language the port's words show in; English itself where that has no text for Key. */
	WELTALLCORE_API std::string_view InMenuLanguage(std::string_view Key, std::string_view English);

	namespace OptionsText
	{
		/** A few of the port's words, written in English and read in the language its menus show. */
		struct FWords
		{
			std::string_view English;
			std::string_view Key;

			/** InKey tells it apart from equal English that other languages say otherwise. */
			constexpr FWords(const char* InEnglish, const char* InKey = nullptr) : English(InEnglish), Key(InKey != nullptr ? std::string_view(InKey) : English) {}
			operator std::string_view() const { return InMenuLanguage(Key, English); }
			friend constexpr bool operator==(const FWords& A, const FWords& B) { return A.Key == B.Key; }
			friend bool operator==(std::string_view A, const FWords& B) { return A == std::string_view(B); }
		};

		/** What a row does or an action tells: up to three lines, broken as the language needs, and where the text itself breaks one. */
		struct FHelp
		{
			std::string_view English;

			constexpr FHelp(const char* InEnglish) : English(InEnglish) {}
			std::string_view Shown() const { return InMenuLanguage(English, English); }
			constexpr bool IsEmpty() const { return English.empty(); }
		};

		using FHelpLines = std::array<std::string, 3>;

		/** A help line's width, in the 4-pixel units of the message font: a letter takes 2. */
		inline constexpr int32 HelpWidth = 61;

		/**
		 * Text broken into lines as wide as the options screen's help, or Width: between words, also those of Japanese as far
		 * as its characters tell them, or between any of its characters where that would take more than a help's lines; never
		 * before a mark that closes or after one that opens.
		 */
		WELTALLCORE_API std::vector<std::string> BreakLines(std::string_view Text, int32 Width = HelpWidth);

		/** Name cut to Letters letters' width, two dots for what is left out. */
		WELTALLCORE_API std::string Shorten(std::string_view Name, int32 Letters);

		/** A long name broken anywhere into a help's lines, its end cut short where it does not fit. */
		WELTALLCORE_API FHelpLines BreakName(std::string_view Name);

		/** Text with each "{}" replaced by the next of Values, in order. */
		WELTALLCORE_API std::string Fill(std::string_view Text, std::initializer_list<std::string_view> Values);

		/**
		 * Count of something: One for one, else Many with the number in its "{}". Russian has three words for many, a "|"
		 * between them: for numbers that end in 1, in 2 to 4, and the rest.
		 */
		WELTALLCORE_API std::string Counted(const FWords& One, const FWords& Many, int32 Count);

		/** A help's lines, each "{}" replaced by the next of Values before they are broken. */
		WELTALLCORE_API FHelpLines Fill(const FHelp& Help, std::initializer_list<std::string_view> Values = {});
	}
}
