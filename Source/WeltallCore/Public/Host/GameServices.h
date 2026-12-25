#pragma once

#include "Game/GameRun.h"
#include "Menu/MenuProgram.h"

#include <functional>

namespace Weltall
{
	class FAchievements;
	class FGameDiscs;
	class FPlayerMods;
	class FSettingsKeeper;

	/** What a host gives the game it runs, besides what the run starts with (FGameRunSetup). What is pointed to must outlive the run. */
	struct FGameServices
	{
		FSettingsKeeper* Settings = nullptr;
		FGameDiscs* Discs = nullptr;
		const FPlayerMods* Mods = nullptr;
		FSaveStore* Saves = nullptr;
		FSaveStateSlots* States = nullptr;
		/** None: the services they stand for are missing from the menus, or, for the glyphs, the original's own buttons are shown. */
		const IButtonGlyphs* Glyphs = nullptr;
		IMenuKeys* Keys = nullptr;
		IMenuAssets* Assets = nullptr;
		IMenuDeviceFiles* DeviceFiles = nullptr;
		IMenuDiscFolder* DiscFolder = nullptr;
		IMenuUpdates* Updates = nullptr;
		/** The game's achievements, and the text typed to sign in for them. */
		FAchievements* Achievements = nullptr;
		IMenuTyping* Typing = nullptr;
		std::function<FDisplayModes()> DisplayModes;
		/** Closes the game, which the title's Exit orb asks for. */
		std::function<void()> Quit;
		/** The discs were looked for again, before the game reads one it found: what else is read beside them goes to them. */
		std::function<void()> DiscsLookedFor;
		/** Why the game stopped, told once. */
		FGameRun::FStopped Stopped;
	};

	/**
	 * Gives a run just started its host's services: the player's settings, saves, discs and mods, and what the options
	 * screen offers. A disc the game asks for later is looked for again and takes the mods' files before it is read.
	 */
	WELTALLCORE_API void GiveServices(FGameRun& Run, FGameServices Services);
}
