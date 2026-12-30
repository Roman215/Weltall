#pragma once

#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Weltall
{
	class FGameFileIndex;
	class FIso9660;

	/** The language of a game disc's text. */
	enum class EDiscLanguage : uint8
	{
		/** As a setting: whichever plays by itself (FGameLibrary); no disc's own. */
		Automatic,
		English,
		Japanese,
		French,
		Italian,
		Spanish,
		Portuguese,
		Russian,
		German,
		/** Another a translation is in. */
		Other,
	};

	/** The languages a player's discs give, as FGameLibrary finds them. */
	struct FGameLanguages
	{
		/** Those of the discs found, in EDiscLanguage's order. */
		std::vector<EDiscLanguage> Found;
		/** The discs' that play. */
		EDiscLanguage Played = EDiscLanguage::Automatic;
		/** The one a mod puts the game in (the Italian patch); Automatic for none. */
		EDiscLanguage Mod = EDiscLanguage::Automatic;

		/** The language the player reads the game in. */
		EDiscLanguage Text() const { return Mod != EDiscLanguage::Automatic ? Mod : Played; }
		bool operator==(const FGameLanguages&) const = default;
	};

	/**
	 * The language a patched disc's text is in, by the small words of its menus' help, whose plain letters every
	 * translation keeps at their places, or by its kernel's letters (the Russian): English for a patch that translates
	 * nothing, Other where no known language's words are among them.
	 */
	WELTALLCORE_API EDiscLanguage LanguageOfText(const FIso9660& Disc);
}
