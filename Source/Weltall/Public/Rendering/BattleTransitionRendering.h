#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "Scene/BattleTransitionDraw.h"

/**
 * Adds the passes that draw a transition into Area of Output: the background over the whole area, then the triangles,
 * textured from Picture (the screen's last picture as it filled an area of this size), the 320 x 224
 * screen filling the area's height at the centre of its width.
 */
WELTALL_API void AddBattleTransitionPasses(FRDGBuilder& GraphBuilder, FRDGTextureRef Picture, const Weltall::FBattleTransitionDraw& Draw, FRDGTextureRef Output,
	const FIntRect& Area);

/** Adds the pass that draws only the triangles of a transition's drawing into Area of Output, over what it holds there (as above). */
WELTALL_API void AddBattleTransitionTriangles(FRDGBuilder& GraphBuilder, FRDGTextureRef Picture, const Weltall::FBattleTransitionDraw& Draw, FRDGTextureRef Output,
	const FIntRect& Area);
