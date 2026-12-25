#include "Text/MesEncoding.h"

namespace Weltall
{
	const FMesEncoding& FMesEncoding::Usa()
	{
		static const FMesEncoding Encoding;
		return Encoding;
	}

	const FMesEncoding& FMesEncoding::Japanese()
	{
		static const FMesEncoding Encoding{0xF8, 0x4F, 0x15, 0, 0, {{{0xF8, 0x27}, {0xF8, 0x28}, {0xF8, 0x29}, {0xF8, 0x21}}}, 0x612, 3, {0xFE, 0x80}};
		return Encoding;
	}

	const FMesEncoding& FMesEncoding::Russian()
	{
		static const FMesEncoding Encoding = []
		{
			FMesEncoding Made;
			Made.FirstLetter = 0x93;
			Made.PastLetters = 0xB7;
			return Made;
		}();
		return Encoding;
	}
}
