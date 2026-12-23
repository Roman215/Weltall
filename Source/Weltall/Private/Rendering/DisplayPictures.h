#pragma once

#include "CoreMinimal.h"
#include "Display/DisplayDevice.h"
#include "Display/DisplayFrame.h"
#include "RenderGraphFwd.h"
#include "RendererInterface.h"
#include "Rendering/BattleScreenWaveRendering.h"
#include "Rendering/BattlingTrailsRendering.h"
#include "Rendering/ScreenArea.h"

/**
 * The picture of a display frame, drawn from its layers the first time a frame shows it and kept for the ones after; again
 * only for an output or an area of another size. Drawn and released on the rendering thread.
 */
class FDisplayPictureTextures final : public Weltall::IDisplayPicture
{
public:
	/** Made on the game thread. */
	static std::shared_ptr<FDisplayPictureTextures> Make(Weltall::FDisplayFrame Shown);

	/** The picture as Area shows it, at its size. */
	FRDGTextureRef OfArea(FRDGBuilder& GraphBuilder, const FScreenArea& Area);
	/** A whole output like Output with the picture in Area of it, what is drawn beside the area included. */
	FRDGTextureRef OfOutput(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, const FScreenArea& Area);
	/** The picture at the game's own 320 x 224, a pixel of the screen a texel. */
	FRDGTextureRef OfScreen(FRDGBuilder& GraphBuilder);

private:
	/** A picture kept, and the area it was drawn in. */
	struct FDrawn
	{
		TRefCountPtr<IPooledRenderTarget> Target;
		FScreenArea Area;
	};

	explicit FDisplayPictureTextures(Weltall::FDisplayFrame InShown) : Shown(MoveTemp(InShown)) {}

	FRDGTextureRef Draw(FRDGBuilder& GraphBuilder, FIntPoint Size, EPixelFormat Format, const FScreenArea& Area, FDrawn& Into) const;

	const Weltall::FDisplayFrame Shown;
	FDrawn DrawnArea;
	FDrawn DrawnOutput;
	FDrawn DrawnScreen;
};

/** The two draw buffers of a demonstration of the arena's or of a battle's screen wave, whichever draws into them. */
class FDisplayPictureBuffers final : public Weltall::IDisplayBuffers
{
public:
	const TSharedRef<FBattlingTrailsBuffers> Trails = FBattlingTrailsBuffers::Make();
	const TSharedRef<FBattleScreenWaveBuffers> Wave = FBattleScreenWaveBuffers::Make();
};

/** A display frame's picture and buffers, made by FGameDisplayDevice. */
inline FDisplayPictureTextures& PictureTexturesOf(Weltall::IDisplayPicture& Picture)
{
	return static_cast<FDisplayPictureTextures&>(Picture);
}

inline const FDisplayPictureBuffers& PictureBuffersOf(const Weltall::IDisplayBuffers& Buffers)
{
	return static_cast<const FDisplayPictureBuffers&>(Buffers);
}
