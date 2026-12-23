#include "DisplayScreenFrame.h"

#include "Rendering/DisplayFrameRendering.h"

void FDisplayScreenFrame::AddPasses(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, const FScreenArea& Area) const
{
	AddDisplayLayerPasses(GraphBuilder, Frame, Output, Area);
}

TSharedRef<FDisplayScreenFrame> FDisplayScreenFrames::Take()
{
	TSharedRef<FDisplayScreenFrame>* Free = Frames.FindByPredicate([](const TSharedRef<FDisplayScreenFrame>& Candidate) { return Candidate.IsUnique(); });
	const TSharedRef<FDisplayScreenFrame> Next = Free != nullptr ? *Free : Frames.Add_GetRef(MakeShared<FDisplayScreenFrame>());
	Next->Frame.Clear();
	return Next;
}
