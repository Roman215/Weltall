#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "RendererInterface.h"

/**
 * Adds a pass drawing Area of Source into the same place of Output as the arena's demonstration copies its frame before
 * under the next: each pixel's 5-bit channels at 70h/80h of their value, the black pixels left out, Output keeping what it
 * holds there (BattlingTrails.usf).
 */
WELTALL_API void AddBattlingTrailsPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Source, FRDGTextureRef Output, const FIntRect& Area);

/**
 * The demonstration's two pictures, as the console's two draw buffers it never clears: each frame of the program is drawn
 * over the one before last, after the last is copied in dimmed. They start black. Kept on the rendering thread.
 */
class FBattlingTrailsBuffers
{
public:
	/** Made on the game thread, released on the rendering thread. */
	static TSharedRef<FBattlingTrailsBuffers> Make();

	/** The latest picture, at Output's size: the frame of the program's Pass drawn into it once, by DrawScene over the frame before. */
	FRDGTextureRef Latest(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, const FIntRect& Area, uint32 Pass, TFunctionRef<void(FRDGTextureRef)> DrawScene);

private:
	FBattlingTrailsBuffers() = default;

	TRefCountPtr<IPooledRenderTarget> Pictures[2];
	int32 Shown = 0;
	uint32 PassDrawn = 0;
};
