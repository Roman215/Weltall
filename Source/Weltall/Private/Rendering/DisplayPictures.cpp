#include "DisplayPictures.h"

#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Rendering/DisplayFrameRendering.h"

std::shared_ptr<FDisplayPictureTextures> FDisplayPictureTextures::Make(Weltall::FDisplayFrame Shown)
{
	return std::shared_ptr<FDisplayPictureTextures>(new FDisplayPictureTextures(MoveTemp(Shown)), [](FDisplayPictureTextures* Released)
	{
		ENQUEUE_RENDER_COMMAND(ReleaseDisplayPicture)([Released](FRHICommandListImmediate&) { delete Released; });
	});
}

FRDGTextureRef FDisplayPictureTextures::OfArea(FRDGBuilder& GraphBuilder, const FScreenArea& Area)
{
	return Draw(GraphBuilder, Area.Size(), PF_B8G8R8A8, Area.At(FIntPoint::ZeroValue), DrawnArea);
}

FRDGTextureRef FDisplayPictureTextures::OfOutput(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, const FScreenArea& Area)
{
	return Draw(GraphBuilder, Output->Desc.Extent, Output->Desc.Format, Area, DrawnOutput);
}

FRDGTextureRef FDisplayPictureTextures::OfScreen(FRDGBuilder& GraphBuilder)
{
	const FIntPoint Size(Weltall::PlayScreen.Width, Weltall::PlayScreen.Height);
	return Draw(GraphBuilder, Size, PF_B8G8R8A8, FScreenArea(FIntRect(FIntPoint::ZeroValue, Size)), DrawnScreen);
}

FRDGTextureRef FDisplayPictureTextures::Draw(FRDGBuilder& GraphBuilder, FIntPoint Size, EPixelFormat Format, const FScreenArea& Area, FDrawn& Into) const
{
	if (Into.Target.IsValid() && Into.Target->GetDesc().Extent == Size && Into.Target->GetDesc().Format == Format && Into.Area == Area)
	{
		return GraphBuilder.RegisterExternalTexture(Into.Target);
	}
	FRDGTextureRef Picture = GraphBuilder.CreateTexture(
		FRDGTextureDesc::Create2D(Size, Format, FClearValueBinding::Black, TexCreate_RenderTargetable | TexCreate_ShaderResource), TEXT("DisplayPicture"));
	AddClearRenderTargetPass(GraphBuilder, Picture, FLinearColor::Black);
	AddDisplayLayerPasses(GraphBuilder, Shown, Picture, Area);
	GraphBuilder.QueueTextureExtraction(Picture, &Into.Target);
	Into.Area = Area;
	return Picture;
}
