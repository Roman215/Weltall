#pragma once

#include "CoreMinimal.h"
#include "Host/PlayerFolders.h"

#include <filesystem>

/**
 * Where the player's settings, saves and save states are: a desktop package with a Portable folder keeps them there. The
 * first call of a package moves a profile that an earlier version kept elsewhere.
 */
WELTALL_API const Weltall::FPlayerProfile& PlayerProfile();

/** A path of the core's as the engine names it: a full one, with forward slashes. */
WELTALL_API FString EnginePath(const std::filesystem::path& Path);
