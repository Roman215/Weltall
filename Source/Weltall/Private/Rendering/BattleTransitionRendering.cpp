#include "Rendering/BattleTransitionRendering.h"

#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/FieldPictureRendering.h"

void AddBattleTransitionPasses(FRDGBuilder& GraphBuilder, FRDGTextureRef Picture, const Weltall::FBattleTransitionDraw& Draw, FRDGTextureRef Output, const FIntRect& Area)
{
	if (Area.Width() <= 0 || Area.Height() <= 0)
	{
		return;
	}
	AddClearRenderTargetPass(GraphBuilder, Output, FLinearColor(Draw.Background.X, Draw.Background.Y, Draw.Background.Z), Area);
	AddBattleTransitionTriangles(GraphBuilder, Picture, Draw, Output, Area);
}

void AddBattleTransitionTriangles(FRDGBuilder& GraphBuilder, FRDGTextureRef Picture, const Weltall::FBattleTransitionDraw& Draw, FRDGTextureRef Output, const FIntRect& Area)
{
	if (Picture == nullptr || Area.Width() <= 0 || Area.Height() <= 0)
	{
		return;
	}
	AddFieldPicturePass(GraphBuilder, Picture, Output, Weltall::BattleTransitionTriangles(Draw, {Area.Min.X, Area.Min.Y, Area.Width(), Area.Height()}));
}
