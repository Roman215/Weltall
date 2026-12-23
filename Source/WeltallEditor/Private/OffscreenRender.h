#pragma once

#include "CoreMinimal.h"
#include "Presentation/GameScreen.h"
#include "Presentation/TouchControls.h"
#include "Screens/GameScreen.h"
#include "Rendering/DrawListRendering.h"

class FFieldSceneMesh;
class FVramTexture;
class FMoviePictureTexture;

namespace Weltall
{
	struct FFieldSceneDraw;
}

/** Draws a 2D layer over black, its game screen (Screen of its own pixels) filling a target of the given size, and reads the pixels back. */
TArray<FColor> RenderDrawListOffscreen(const FVramTexture& Vram, const FDrawListFrame& Frame, FIntPoint Size, Weltall::FScreenSize Screen);

/** Draws a movie picture over black, its game screen filling a target of the given size, and reads the pixels back. */
TArray<FColor> RenderMovieOffscreen(const FMoviePictureTexture& Picture, FIntPoint Size, Weltall::FScreenSize Screen, const Weltall::FScreenRect& Placement);

/** Draws a frame of a field map over black, filling a target of the given size, and reads the pixels back. */
TArray<FColor> RenderFieldSceneOffscreen(const FFieldSceneMesh& Mesh, const FVramTexture& Vram, const Weltall::FFieldSceneDraw& Draw, FIntPoint Size);

/** Draws a screen's captured frame over black as the display draws it (its picture's shape, its CRT filter, the touch controls) in a target of the given size, and reads the pixels back. */
TArray<FColor> RenderScreenFrameOffscreen(const IScreenFrame& Frame, FIntPoint Size, const Weltall::FDisplayOptions& Options = {},
	const Weltall::FTouchControlsDraw& Touch = {});

/** Runs AddPasses into a black target of the given size on the rendering thread and reads the pixels back. */
TArray<FColor> RenderPassesOffscreen(FIntPoint Size, TFunctionRef<void(FRDGBuilder&, FRDGTextureRef)> AddPasses);
