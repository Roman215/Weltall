#pragma once

#include "Foundation/Types.h"
#include "Media/DiscLanguage.h"

namespace Weltall
{
	/** The voice track used by new movies and battles; text follows the gameplay disc. */
	enum class EVoiceLanguage : uint8
	{
		Automatic,
		English,
		Japanese,
	};

	/** When movies show subtitles, which the supported undub's discs and Perfect Works Build carry. */
	enum class EMovieSubtitles : uint8
	{
		/** With the movies' Japanese sound (the undub's), as the undub shows them; a translation's with its own sound. */
		Automatic,
		/** Also over the USA's English sound, whose pictures are the same. */
		On,
		Off,
	};

	/** Whose movie subtitles are shown: each a translation of the Japanese sound, in the undub's form. */
	enum class EMovieSubtitleSource : uint8
	{
		/** Perfect Works Build's while the game uses the mod, otherwise those that go with the movie's sound; any where only it is there. */
		Automatic,
		/** The supported undub's, from its discs. */
		Undub,
		/** Perfect Works Build's, from the player's copy of its release. */
		PerfectWorks,
		/** Those the disc being played carries (a translation's or another patch's). */
		ThisDisc,
	};

	/** The voices and movie subtitles the player's discs and mods give, which the Sound page's rows offer. */
	struct FSoundSources
	{
		/** USA discs: the English voices. */
		bool bEnglish = false;
		/** The supported undub's discs: the Japanese voices, and its movie subtitles. */
		bool bUndub = false;
		/** Perfect Works Build's movie subtitles. */
		bool bPerfectWorksSubtitles = false;
		/** The game plays with Perfect Works Build, whose subtitles Auto then shows before the undub's. */
		bool bPerfectWorksInUse = false;
		/** A patched USA disc carries movie subtitles of its own (the French translation's, Perfect Works Build's). */
		bool bDiscSubtitles = false;
		/** The Japanese release is played, with its own voices and no subtitles. */
		bool bJapaneseRelease = false;
		/** The languages the discs give the game in: which plays is the player's choice. */
		FGameLanguages Languages{};

		bool HasSubtitles() const { return bUndub || bPerfectWorksSubtitles || bDiscSubtitles; }
		bool operator==(const FSoundSources&) const = default;
	};
}
