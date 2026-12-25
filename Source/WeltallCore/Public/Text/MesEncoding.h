#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Weltall
{
	/** A glyph as text stores it: one byte (lead 0), or a lead byte (FEh, FFh; F8h up in the Japanese release) and a second byte. */
	struct FMesCode
	{
		uint8 Lead = 0;
		uint8 Code = 0;

		bool operator==(const FMesCode&) const = default;
	};

	/** What a release's text codes mean where its font alone cannot say it. The control codes below 10h are alike. */
	struct FMesEncoding
	{
		/** Codes from here take a second byte. */
		uint8 LeadByte = 0xFE;
		/** One-byte glyphs below this are 8 pixels wide; every other glyph is 12, but for SecondNarrow's. */
		uint8 FirstWideGlyph = 0x61;
		/** The glyphs of the first lead byte's page below this are 8 pixels wide too. */
		uint8 SecondNarrow = 0;
		/** So are the one-byte glyphs from FirstLetter to below PastLetters: a translation's letters in the kana's place. */
		uint8 FirstLetter = 0;
		uint8 PastLetters = 0;
		/** The controller's buttons: Circle, Square, Triangle, Cross. */
		std::array<FMesCode, 4> Buttons{{{0, 0x6E}, {0, 0x6F}, {0, 0x70}, {0, 0x7F}}};
		/** The glyphs of two bytes, from LeadByte 00 on. */
		int32 LaterGlyphs = 0x3D;
		/** Glyphs the port adds for plain characters the font lacks, from FirstAdded on. */
		int32 AddedGlyphs = 0;
		FMesCode FirstAdded;

		/** The USA release's, which the translations made from it keep. */
		WELTALLCORE_API static const FMesEncoding& Usa();
		/** The Japanese release's, with glyphs of its own for every kana and kanji. */
		WELTALLCORE_API static const FMesEncoding& Japanese();
		/** The Russian translation's: the USA release's, with its own Cyrillic letters in the place of some kana. */
		WELTALLCORE_API static const FMesEncoding& Russian();

		bool IsJapanese() const { return LeadByte == 0xF8; }
		bool IsRussian() const { return PastLetters != 0; }
		/** Whether Code's glyph is 8 pixels wide. */
		bool IsNarrow(FMesCode Code) const
		{
			return Code.Lead == 0 ? Code.Code < FirstWideGlyph || (Code.Code >= FirstLetter && Code.Code < PastLetters)
				: Code.Lead == LeadByte && Code.Code < SecondNarrow;
		}
	};
}
