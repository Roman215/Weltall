#pragma once

#include "Foundation/Types.h"
#include "Text/MesFont.h"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace Weltall
{
	/** A glyph's code at the start of a text, and how many of the text's bytes its character takes. */
	struct FMesCharacterCode
	{
		FMesCode Code;
		std::size_t Bytes = 0;
	};

	/**
	 * The characters text is written in, each standing for one glyph of the font: a character is one Unicode code
	 * point, kept as UTF-8. A glyph stands for at most one character and a character for at most one glyph. The
	 * controller's buttons and the box glyph are marks of their own ({Circle}, {box}: MesText.h), never characters.
	 */
	class FMesCharacters
	{
	public:
		/** The English script's own: letters, digits, the space and its marks, each one narrow glyph. */
		WELTALLCORE_API static const FMesCharacters& Plain();

		/**
		 * Every glyph of the USA font that stands for a character: Plain's, then the Japanese font's symbols it keeps
		 * (the full-width digits, …, ～, ※, the arrows) and its kana as their Unicode forms. Two symbols the font
		 * holds twice (％ and ＆) stand for their first glyph only.
		 */
		WELTALLCORE_API static const FMesCharacters& Font();

		/**
		 * Every glyph of the Japanese release's font that stands for a character: its kana and kanji, its marks and its
		 * full-width letters, and its narrow glyphs as plain letters, digits and marks (FMesFont::CodeOf's included). A
		 * symbol it holds twice (the narrow hyphen) stands for its first glyph only.
		 */
		WELTALLCORE_API static const FMesCharacters& Japanese();

		/**
		 * The Russian translation's font: Font's characters, its own Cyrillic letters in the place of some kana. It types
		 * the other Cyrillic letters with the Latin letters and digits that look alike, which are read as either: written
		 * out, each is the Latin one (InItsLetters makes words of them). Ё, Ъ and Ь it types as Е and Ь's small letter.
		 */
		WELTALLCORE_API static const FMesCharacters& Russian();

		/** The characters of Encoding's font: Font's, Japanese's or Russian's. */
		WELTALLCORE_API static const FMesCharacters& Of(const FMesEncoding& Encoding);

		/** What the codes mean that the characters are written in. */
		const FMesEncoding& Encoding() const { return *CodesEncoding; }

		/** Code stands for Character from now on, the code's earlier character and the character's earlier code let go. */
		WELTALLCORE_API void Set(FMesCode Code, std::string_view Character);

		/** The character Code stands for; empty for none. */
		WELTALLCORE_API std::string_view CharacterOf(FMesCode Code) const;

		/** The glyph the character at Text's start stands for; none for a character none does, or bytes that are not UTF-8. */
		WELTALLCORE_API std::optional<FMesCharacterCode> CodeAt(std::string_view Text) const;

		/** Another character read as Code's glyph, which is written as the one it stands for. */
		WELTALLCORE_API void Read(FMesCode Code, std::string_view Character);

		/**
		 * Text (with its marks in braces) spelled as its readers write it: the Latin letters that stand for others of
		 * their look put back in every word but those with a letter that is Latin only. The codes it is typed in stay.
		 */
		WELTALLCORE_API std::string InItsLetters(std::string Text) const;

	private:
		static uint16 Key(FMesCode Code) { return static_cast<uint16>(Code.Lead << 8 | Code.Code); }

		const FMesEncoding* CodesEncoding = &FMesEncoding::Usa();
		std::unordered_map<uint16, std::string> ByCode;
		std::unordered_map<std::string, uint16> ByCharacter;
	};

	/**
	 * The glyph Font draws for the character at the start of the port's own words, UTF-8: a plain or an accented letter, a
	 * kana or a kanji the font has; a space for one it cannot draw, and for one that keeps two words on a line.
	 */
	WELTALLCORE_API FMesCharacterCode PlainCodeAt(const FMesFont& Font, std::string_view Text);

	/** The length of the UTF-8 sequence at Text's start; 0 where it is not one. */
	WELTALLCORE_API std::size_t Utf8SequenceLength(std::string_view Text);
}
