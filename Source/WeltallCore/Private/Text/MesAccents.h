#pragma once

#include "Text/MesFont.h"

#include <array>
#include <string_view>

/**
 * The letters with accents that the port's own words need and the game's fonts lack, made of the font's plain
 * letters: a small letter's accent stands in the two rows free above it; a capital, which fills the font's height,
 * loses two rows that repeat the one above to make room. The German ß, which no plain letter gives, is drawn whole.
 */
namespace Weltall::MesAccents
{
	enum class EMark : uint8
	{
		Acute,
		Grave,
		Circumflex,
		Diaeresis,
		Tilde,
		Cedilla,
		/** The mark turned upside down: the Spanish ones that open a question and an exclamation. */
		Turned,
		/** No mark but a letter of its own, drawn in its strokes: the German ß. */
		Drawn,
	};

	struct FAccented
	{
		std::string_view Character;
		char Letter = 0;
		EMark Mark = EMark::Acute;
	};

	/** The added letters, in the order of their codes from FirstCode on. */
	inline constexpr std::array<FAccented, 55> Letters{{
		{"á", 'a', EMark::Acute}, {"é", 'e', EMark::Acute}, {"í", 'i', EMark::Acute}, {"ó", 'o', EMark::Acute}, {"ú", 'u', EMark::Acute}, {"ý", 'y', EMark::Acute},
		{"à", 'a', EMark::Grave}, {"è", 'e', EMark::Grave}, {"ì", 'i', EMark::Grave}, {"ò", 'o', EMark::Grave}, {"ù", 'u', EMark::Grave},
		{"â", 'a', EMark::Circumflex}, {"ê", 'e', EMark::Circumflex}, {"î", 'i', EMark::Circumflex}, {"ô", 'o', EMark::Circumflex}, {"û", 'u', EMark::Circumflex},
		{"ä", 'a', EMark::Diaeresis}, {"ë", 'e', EMark::Diaeresis}, {"ï", 'i', EMark::Diaeresis}, {"ö", 'o', EMark::Diaeresis}, {"ü", 'u', EMark::Diaeresis}, {"ÿ", 'y', EMark::Diaeresis},
		{"ã", 'a', EMark::Tilde}, {"õ", 'o', EMark::Tilde}, {"ñ", 'n', EMark::Tilde}, {"ç", 'c', EMark::Cedilla},
		{"Á", 'A', EMark::Acute}, {"É", 'E', EMark::Acute}, {"Í", 'I', EMark::Acute}, {"Ó", 'O', EMark::Acute}, {"Ú", 'U', EMark::Acute}, {"Ý", 'Y', EMark::Acute},
		{"À", 'A', EMark::Grave}, {"È", 'E', EMark::Grave}, {"Ì", 'I', EMark::Grave}, {"Ò", 'O', EMark::Grave}, {"Ù", 'U', EMark::Grave},
		{"Â", 'A', EMark::Circumflex}, {"Ê", 'E', EMark::Circumflex}, {"Î", 'I', EMark::Circumflex}, {"Ô", 'O', EMark::Circumflex}, {"Û", 'U', EMark::Circumflex},
		{"Ä", 'A', EMark::Diaeresis}, {"Ë", 'E', EMark::Diaeresis}, {"Ï", 'I', EMark::Diaeresis}, {"Ö", 'O', EMark::Diaeresis}, {"Ü", 'U', EMark::Diaeresis},
		{"Ã", 'A', EMark::Tilde}, {"Õ", 'O', EMark::Tilde}, {"Ñ", 'N', EMark::Tilde}, {"Ç", 'C', EMark::Cedilla},
		{"¿", '?', EMark::Turned}, {"¡", '!', EMark::Turned}, {"Ÿ", 'Y', EMark::Diaeresis}, {"ß", 's', EMark::Drawn},
	}};

	/** The lead byte no font has a page for, and the first letter's second byte on it, past the control codes'. */
	inline constexpr uint8 Lead = 0xFF;
	inline constexpr uint8 FirstCode = 0x20;

	/** Whether a code is one of these letters'; the lead byte also stands in the game's own text, before the box's. */
	constexpr bool IsLetter(FMesCode Code)
	{
		return Code.Lead == Lead && Code.Code >= FirstCode && Code.Code < FirstCode + Letters.size();
	}

	/** The letter with its mark, made of Plain, the letter's own glyph. */
	FMesFont::FGlyphRows Compose(const FMesFont::FGlyphRows& Plain, const FAccented& Letter);
}
