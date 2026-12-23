#pragma once

#include "Game/SaveStateSlots.h"
#include "Game/SaveStore.h"
#include "Host/GameContent.h"
#include "Host/GameDiscs.h"
#include "Host/LogReport.h"
#include "Host/PlayerFolders.h"
#include "Host/PlayerMods.h"
#include "Host/SettingsKeeper.h"

#include <filesystem>
#include <optional>

namespace Weltall::Sdl
{
	/** Everything the program reads and keeps in files: the port's content, and the player's log, settings, saves, discs and mods. */
	struct FPlayerFiles
	{
		/** The files of the program in ProgramFolder, the discs in Games. */
		explicit FPlayerFiles(const std::filesystem::path& Games);

		/** The saves and states of the edition of the discs that play now, before a game starts: each edition has its own. */
		void OpenSaves();

		FPlayerProfile Profile;
		FLogOutput Log;
		FContentFolder Content;
		FSettingsKeeper Settings;
		FGameDiscs Discs;
		FPlayerMods Mods;
		/** None until OpenSaves. */
		std::optional<FSaveStore> Saves;
		std::optional<FSaveStateSlots> States;
	};
}
