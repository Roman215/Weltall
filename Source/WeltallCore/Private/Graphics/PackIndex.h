#pragma once

#include "Foundation/Types.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <span>
#include <string_view>

namespace Weltall
{
	/** What the lists of the HD packs that hold pictures drawn whole are made of: their digests, FNV-1a in 64 bits, and their lines of words. */
	inline constexpr uint64 PackHashStart = 14695981039346656037ull;

	/** The digest of Bytes, continuing from Hash. */
	inline uint64 PackHashBytes(std::span<const uint8> Bytes, uint64 Hash)
	{
		for (const uint8 Byte : Bytes)
		{
			Hash = (Hash ^ Byte) * 1099511628211ull;
		}
		return Hash;
	}

	/** The digest of the low Count bytes of Value, the lowest first. */
	inline uint64 PackHashNumber(uint64 Value, int32 Count, uint64 Hash)
	{
		for (int32 Byte = 0; Byte < Count; ++Byte)
		{
			Hash = (Hash ^ (Value >> (8 * Byte) & 0xFF)) * 1099511628211ull;
		}
		return Hash;
	}

	/** A line's next word, the line left after it. */
	inline std::string_view NextPackWord(std::string_view& Line)
	{
		const std::size_t From = Line.find_first_not_of(" \t\r");
		if (From == std::string_view::npos)
		{
			Line = {};
			return {};
		}
		const std::size_t End = std::min(Line.find_first_of(" \t\r", From), Line.size());
		const std::string_view Word = Line.substr(From, End - From);
		Line.remove_prefix(End);
		return Word;
	}

	/** The number a whole word is. */
	template <typename T>
	bool ParsePackNumber(std::string_view Word, T& Value, int32 Base = 10)
	{
		const auto [End, Error] = std::from_chars(Word.data(), Word.data() + Word.size(), Value, Base);
		return !Word.empty() && Error == std::errc() && End == Word.data() + Word.size();
	}

	/** The number a line's next word is. */
	template <typename T>
	bool ReadPackNumber(std::string_view& Line, T& Value, int32 Base = 10)
	{
		return ParsePackNumber(NextPackWord(Line), Value, Base);
	}

	/** The decimal number a line's next word is: a sign, digits and a point. Android's C++ library has no from_chars for it. */
	inline bool ReadPackDecimal(std::string_view& Line, float& Value)
	{
		std::string_view Word = NextPackWord(Line);
		const bool bNegative = Word.starts_with('-');
		Word.remove_prefix(bNegative ? 1 : 0);
		const std::size_t Point = Word.find('.');
		uint32 Whole = 0;
		if (!ParsePackNumber(Word.substr(0, Point), Whole))
		{
			return false;
		}
		double Read = Whole;
		if (Point != std::string_view::npos)
		{
			double Share = 1.0;
			for (const char Digit : Word.substr(Point + 1))
			{
				if (Digit < '0' || Digit > '9')
				{
					return false;
				}
				Share /= 10.0;
				Read += (Digit - '0') * Share;
			}
		}
		Value = static_cast<float>(bNegative ? -Read : Read);
		return true;
	}

	/** Calls Take with each line that is neither empty nor a comment, until it says no; the number of that line, 0 when it never did. */
	template <typename TTake>
	std::size_t EachPackLine(std::string_view Text, TTake&& Take)
	{
		for (std::size_t Number = 1; !Text.empty(); ++Number)
		{
			const std::size_t End = std::min(Text.find('\n'), Text.size());
			const std::string_view Line = Text.substr(0, End);
			Text.remove_prefix(std::min(End + 1, Text.size()));
			const std::size_t First = Line.find_first_not_of(" \t\r");
			if (First != std::string_view::npos && Line[First] != '#' && !Take(Line))
			{
				return Number;
			}
		}
		return 0;
	}

	/** Calls Take with each part of Word between commas, until it says no; false then. */
	template <typename TTake>
	bool EachPackItem(std::string_view Word, TTake&& Take)
	{
		while (!Word.empty())
		{
			const std::size_t End = std::min(Word.find(','), Word.size());
			if (!Take(Word.substr(0, End)))
			{
				return false;
			}
			Word.remove_prefix(std::min(End + 1, Word.size()));
		}
		return true;
	}
}
