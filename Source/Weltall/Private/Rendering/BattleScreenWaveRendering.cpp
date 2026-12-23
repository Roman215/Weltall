#include "Rendering/BattleScreenWaveRendering.h"

#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Rendering/BattleTransitionRendering.h"
#include "Rendering/FieldPictureRendering.h"

TSharedRef<FBattleScreenWaveBuffers> FBattleScreenWaveBuffers::Make()
{
	return TSharedRef<FBattleScreenWaveBuffers>(new FBattleScreenWaveBuffers(), [](FBattleScreenWaveBuffers* Released)
	{
		ENQUEUE_RENDER_COMMAND(ReleaseBattleScreenWaveBuffers)([Released](FRHICommandListImmediate&) { delete Released; });
	});
}

void FBattleScreenWaveBuffers::AddPasses(FRDGBuilder& GraphBuilder, FRDGTextureRef Picture, const Weltall::FBattleScreenWaveDraw& Draw, FRDGTextureRef Output,
	const FIntRect& Area)
{
	if (Area.Width() <= 0 || Area.Height() <= 0)
	{
		return;
	}
	if (Draw.bBlack)
	{
		AddClearRenderTargetPass(GraphBuilder, Output, FLinearColor::Black, Area);
		return;
	}
	const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(Output->Desc.Extent, Output->Desc.Format, FClearValueBinding::Black,
		TexCreate_RenderTargetable | TexCreate_ShaderResource);
	const bool bFresh = !Buffers[0].IsValid() || Buffers[0]->GetDesc().Extent != Desc.Extent || Buffers[0]->GetDesc().Format != Desc.Format
		|| BuffersArea != Area;
	FRDGTextureRef Textures[2];
	for (int32 Index = 0; Index < 2; ++Index)
	{
		if (bFresh)
		{
			Textures[Index] = GraphBuilder.CreateTexture(Desc, TEXT("BattleScreenWave"));
			AddClearRenderTargetPass(GraphBuilder, Textures[Index], FLinearColor::Black);
			if (Picture != nullptr)
			{
				AddFieldPicturePass(GraphBuilder, Picture, Textures[Index], Weltall::PictureOver({Area.Min.X, Area.Min.Y, Area.Width(), Area.Height()}, 1.0f));
			}
			GraphBuilder.QueueTextureExtraction(Textures[Index], &Buffers[Index]);
		}
		else
		{
			Textures[Index] = GraphBuilder.RegisterExternalTexture(Buffers[Index]);
		}
	}
	if (bFresh)
	{
		// The frames drawn so far are drawn again from the first.
		BuffersArea = Area;
		Drawn = 0;
		Frames.Restart();
	}
	Furthest = FMath::Max(Furthest, Draw.Position);
	const int32 Shown = FMath::CeilToInt32(Furthest);
	// Each frame before the shown one once, into its own buffer over what that held two frames before.
	while (Drawn < Shown - 1)
	{
		++Drawn;
		AddBattleTransitionTriangles(GraphBuilder, Picture, Frames.Take(Drawn, 1.0f), Textures[Drawn & 1], Area);
	}
	// The shown frame's buffer holds the frame two before it, both buffers the picture before the first two.
	FRHICopyTextureInfo Copy;
	Copy.SourcePosition = FIntVector(Area.Min.X, Area.Min.Y, 0);
	Copy.DestPosition = Copy.SourcePosition;
	Copy.Size = FIntVector(Area.Width(), Area.Height(), 1);
	AddCopyTexturePass(GraphBuilder, Textures[(Shown - 2) & 1], Output, Copy);
	AddBattleTransitionTriangles(GraphBuilder, Picture, Frames.Take(Shown, Furthest - static_cast<float>(Shown - 1)), Output, Area);
}
