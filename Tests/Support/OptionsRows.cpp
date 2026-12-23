#include "Support/OptionsRows.h"

#include "Support/MenuWords.h"

#include <catch_amalgamated.hpp>

namespace Weltall::Testing
{
	void CheckOptionsRowsFit(const std::vector<FSettingsRow>& Rows, const FMesFont& Font)
	{
		for (const FSettingsRow& Row : Rows)
		{
			INFO(Row.Label << " = " << Row.Value);
			CHECK(0x28 + WordsWidth(Font, Row.Label) + 8 <= 0x128 - WordsWidth(Font, Row.Value));
			for (const std::string& Line : Row.Help)
			{
				INFO(Line);
				CHECK(WordsWidth(Font, Line) <= 0x3D * 4);
			}
		}
	}
}
