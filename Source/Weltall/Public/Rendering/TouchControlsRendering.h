#pragma once

#include "CoreMinimal.h"
#include "Presentation/TouchControls.h"
#include "RenderGraphFwd.h"

/** Draws the touch pad's controls over Output, each in its own square. */
WELTALL_API void AddTouchControlsPasses(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, const Weltall::FTouchControlsDraw& Controls);
