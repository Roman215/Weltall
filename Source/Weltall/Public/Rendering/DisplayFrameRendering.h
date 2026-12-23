#pragma once

#include "CoreMinimal.h"
#include "Display/DisplayFrame.h"
#include "RenderGraphFwd.h"
#include "Rendering/ScreenArea.h"

/** Adds the passes that draw Frame's layers into Area of Output, over what it holds. What they are drawn from is FGameDisplayDevice's. */
WELTALL_API void AddDisplayLayerPasses(FRDGBuilder& GraphBuilder, const Weltall::FDisplayFrame& Frame, FRDGTextureRef Output, const FScreenArea& Area);
