#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "RendererInterface.h"
#include "Scene/BattleScreenWaveDraw.h"

/**
 * The screen wave's two draw buffers, which it never clears, at the output's size: each starts as the picture of the
 * screen before the wave, and each frame is averaged over what its buffer held two frames before. A displayed frame
 * shows the buffer of its frame with that frame's triangles over it, Alpha of the way from those of the frame before.
 * Kept on the rendering thread from one displayed frame to the next, which draws into the buffers every frame they
 * have not taken yet, in order (another output or area replays them from the picture).
 */
class WELTALL_API FBattleScreenWaveBuffers
{
public:
	/** Made on the game thread, released on the rendering thread. */
	static TSharedRef<FBattleScreenWaveBuffers> Make();

	/** Adds the passes that draw Draw into Area of Output, textured from Picture (the screen before the wave at the area's size; none: black). */
	void AddPasses(FRDGBuilder& GraphBuilder, FRDGTextureRef Picture, const Weltall::FBattleScreenWaveDraw& Draw, FRDGTextureRef Output, const FIntRect& Area);

private:
	FBattleScreenWaveBuffers() = default;

	Weltall::FBattleScreenWaveFrames Frames;
	TRefCountPtr<IPooledRenderTarget> Buffers[2];
	FIntRect BuffersArea;
	/** The latest frame drawn into the buffers, and the furthest place shown: a frame drawn again shows no earlier one. */
	int32 Drawn = 0;
	float Furthest = 0.0f;
};
