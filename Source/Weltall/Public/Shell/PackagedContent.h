#pragma once

#include "Host/GameContent.h"

/**
 * The port's own content the game is packaged with (Content): its story's documents and example scenes, read through the
 * engine's files, as Android keeps them inside the app's package, where no other reach.
 */
WELTALL_API const Weltall::IGameContent& PackagedContent();
