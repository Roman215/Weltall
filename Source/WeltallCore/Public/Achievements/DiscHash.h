#pragma once

#include "Foundation/Types.h"

#include <optional>
#include <string>

namespace Weltall
{
	class FIso9660;

	/** What RetroAchievements knows a PlayStation disc by: the hash of its boot program, name and all, as the player's image has it, no mod's changes in it. None for a disc without one. */
	WELTALLCORE_API std::optional<std::string> AchievementsHash(const FIso9660& Disc);

	/**
	 * The hash of the USA release's disc that Disc, one the port plays, is a copy of: a translated or patched one, or the
	 * Japanese release's, whose game runs by the USA release's programs here. None for a disc of any other game.
	 */
	WELTALLCORE_API std::optional<std::string> UsaReleaseHash(const FIso9660& Disc);
}
