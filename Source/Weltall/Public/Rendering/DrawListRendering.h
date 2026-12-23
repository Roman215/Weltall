#pragma once

#include "CoreMinimal.h"
#include "Presentation/DrawListBatch.h"
#include "Presentation/GameScreen.h"
#include "RenderGraphFwd.h"

#include <vector>

class FVramTexture;

/** One displayed frame of a screen's 2D layer (Weltall::FDrawListFrame). */
using FDrawListFrame = Weltall::FDrawListFrame;

/**
 * Adds the passes that draw a frame's 2D layer over Output, with the game screen (Screen of its own
 * pixels) filling ScreenRect of it, nothing drawn above or below its rows. Textured primitives fetch their
 * texels from Vram through their pages and CLUTs.
 */
WELTALL_API void AddDrawListPasses(FRDGBuilder& GraphBuilder, const FVramTexture& Vram, const FDrawListFrame& Frame, FRDGTextureRef Output,
	const FIntRect& ScreenRect, Weltall::FScreenSize Screen);
