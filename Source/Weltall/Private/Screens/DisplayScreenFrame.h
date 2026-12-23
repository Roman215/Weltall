#pragma once

#include "CoreMinimal.h"
#include "Display/DisplayFrame.h"
#include "Screens/GameScreen.h"

/** A frame of the game's display (Weltall::FDisplayFrame), drawn as FGameDisplayDevice keeps what it is drawn from. */
class FDisplayScreenFrame final : public IScreenFrame
{
public:
	virtual void AddPasses(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, const FScreenArea& Area) const override;
	virtual Weltall::FScreenSize ScreenSize() const override { return Frame.Screen; }

	Weltall::FDisplayFrame Frame;
};

/** Frames to hand out, each filled again once the rendering thread has let go of it. */
class FDisplayScreenFrames
{
public:
	/** One with nothing in it yet. */
	TSharedRef<FDisplayScreenFrame> Take();

private:
	TArray<TSharedRef<FDisplayScreenFrame>> Frames;
};
