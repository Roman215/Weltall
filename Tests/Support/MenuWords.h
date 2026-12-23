#pragma once

#include "Text/MesFont.h"

#include <functional>
#include <string_view>

namespace Weltall::Testing
{
	/** The width in pixels of the port's own words as the menus draw them; the test fails for a character the font lacks. */
	int32 WordsWidth(const FMesFont& Font, std::string_view Words);

	/**
	 * Runs Check in each language of the menus, with the font of the game it shows in: the USA release's, and the Japanese
	 * release's for Japanese, which is left out without its disc. The menus are in English again afterwards.
	 */
	void InEachMenuLanguage(const std::function<void(const FMesFont&)>& Check);
}
