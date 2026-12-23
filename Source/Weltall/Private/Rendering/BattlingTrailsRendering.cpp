#include "Rendering/BattlingTrailsRendering.h"

#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "ShaderParameterStruct.h"

namespace
{
	class FBattlingTrailsPS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBattlingTrailsPS);
		SHADER_USE_PARAMETER_STRUCT(FBattlingTrailsPS, FGlobalShader);

		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Source)
			RENDER_TARGET_BINDING_SLOTS()
		END_SHADER_PARAMETER_STRUCT()
	};
}

IMPLEMENT_GLOBAL_SHADER(FBattlingTrailsPS, "/Weltall/Private/BattlingTrails.usf", "MainPS", SF_Pixel);

void AddBattlingTrailsPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Source, FRDGTextureRef Output, const FIntRect& Area)
{
	if (Area.Width() <= 0 || Area.Height() <= 0)
	{
		return;
	}
	FBattlingTrailsPS::FParameters* Parameters = GraphBuilder.AllocParameters<FBattlingTrailsPS::FParameters>();
	Parameters->Source = Source;
	Parameters->RenderTargets[0] = FRenderTargetBinding(Output, ERenderTargetLoadAction::ELoad);
	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	const TShaderMapRef<FBattlingTrailsPS> PixelShader(ShaderMap);
	FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("BattlingTrails"), PixelShader, Parameters, Area);
}

TSharedRef<FBattlingTrailsBuffers> FBattlingTrailsBuffers::Make()
{
	return TSharedRef<FBattlingTrailsBuffers>(new FBattlingTrailsBuffers(), [](FBattlingTrailsBuffers* Released)
	{
		ENQUEUE_RENDER_COMMAND(ReleaseBattlingTrails)([Released](FRHICommandListImmediate&) { delete Released; });
	});
}

FRDGTextureRef FBattlingTrailsBuffers::Latest(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, const FIntRect& Area, uint32 Pass,
	TFunctionRef<void(FRDGTextureRef)> DrawScene)
{
	const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(Output->Desc.Extent, Output->Desc.Format, FClearValueBinding::Black,
		TexCreate_RenderTargetable | TexCreate_ShaderResource);
	const bool bFresh = !Pictures[0].IsValid() || Pictures[0]->GetDesc().Extent != Desc.Extent || Pictures[0]->GetDesc().Format != Desc.Format;
	FRDGTextureRef Textures[2];
	for (int32 Index = 0; Index < 2; ++Index)
	{
		if (bFresh)
		{
			Textures[Index] = GraphBuilder.CreateTexture(Desc, TEXT("BattlingTrails"));
			AddClearRenderTargetPass(GraphBuilder, Textures[Index], FLinearColor::Black);
			GraphBuilder.QueueTextureExtraction(Textures[Index], &Pictures[Index]);
		}
		else
		{
			Textures[Index] = GraphBuilder.RegisterExternalTexture(Pictures[Index]);
		}
	}
	if (bFresh || Pass != PassDrawn)
	{
		const int32 Next = 1 - Shown;
		AddBattlingTrailsPass(GraphBuilder, Textures[Shown], Textures[Next], Area);
		DrawScene(Textures[Next]);
		Shown = Next;
		PassDrawn = Pass;
	}
	return Textures[Shown];
}
