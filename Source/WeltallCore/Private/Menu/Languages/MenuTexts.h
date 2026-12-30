#pragma once

#include "Menu/MenuLanguage.h"

/**
 * The port's words in each language but English, one file a language: every text of Menu/OptionsText.h by its key. A
 * text keeps its key's "{}"s, which are filled in the same order, and its "\n"s where they part a name from the rest. A
 * help has to fit in three lines of 30 letters (20 kana or kanji), a row's label and value together in 31, and Japanese
 * and Russian can only use what the font of the discs in it has. MenuLanguageTests checks all of it.
 */
namespace Weltall::MenuTexts
{
	std::span<const FTranslation> French();
	std::span<const FTranslation> Italian();
	std::span<const FTranslation> Spanish();
	std::span<const FTranslation> Portuguese();
	std::span<const FTranslation> Japanese();
	std::span<const FTranslation> Russian();
	std::span<const FTranslation> German();
}
