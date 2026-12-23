#pragma once

#include "CoreMinimal.h"
#include "Textures/TextureModLibrary.h"

/** The local texture replacements and captures of all that is drawn, for this GPU. Game thread only, while the renderer runs. */
WELTALL_API Weltall::FTextureModLibrary& TextureMods();
