#include "Rendering/FieldPictureRendering.h"

#include "CommonRenderResources.h"
#include "FieldPictureShaders.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"

IMPLEMENT_GLOBAL_SHADER(FFieldPictureVS, "/Weltall/Private/FieldPicture.usf", "MainVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FFieldPicturePS, "/Weltall/Private/FieldPicture.usf", "MainPS", SF_Pixel);

namespace
{
	BEGIN_SHADER_PARAMETER_STRUCT(FFieldPicturePassParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, Vertices)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, Shades)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Source)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
}

void AddFieldPicturePass(FRDGBuilder& GraphBuilder, FRDGTextureRef Source, FRDGTextureRef Output, const Weltall::FFieldPictureDraw& Picture)
{
	if (Picture.Vertices.empty())
	{
		return;
	}
	const uint32 Count = static_cast<uint32>(Picture.Vertices.size());
	FRDGBufferRef Buffer = CreateStructuredBuffer(GraphBuilder, TEXT("FieldPictureVertices"), sizeof(Weltall::FFloat4), Count, Picture.Vertices.data(),
		Picture.Vertices.size_bytes());
	// A picture without shades still binds one.
	const bool bShaded = Picture.Shades.size() == Picture.Vertices.size();
	static constexpr float Unshaded = 1.0f;
	const std::span<const float> Shades = bShaded ? Picture.Shades : std::span(&Unshaded, 1);
	FRDGBufferRef ShadeBuffer = CreateStructuredBuffer(GraphBuilder, TEXT("FieldPictureShades"), sizeof(float), static_cast<uint32>(Shades.size()), Shades.data(),
		Shades.size_bytes());
	FFieldPicturePassParameters* PassParameters = GraphBuilder.AllocParameters<FFieldPicturePassParameters>();
	PassParameters->Vertices = GraphBuilder.CreateSRV(Buffer);
	PassParameters->Shades = GraphBuilder.CreateSRV(ShadeBuffer);
	PassParameters->Source = Source;
	PassParameters->RenderTargets[0] = FRenderTargetBinding(Output, Picture.bClearFirst ? ERenderTargetLoadAction::EClear : ERenderTargetLoadAction::ELoad);

	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	TShaderMapRef<FFieldPictureVS> VertexShader(ShaderMap);
	TShaderMapRef<FFieldPicturePS> PixelShader(ShaderMap);
	const FIntPoint TargetSize = Output->Desc.Extent;
	GraphBuilder.AddPass(RDG_EVENT_NAME("FieldPicture"), PassParameters, ERDGPassFlags::Raster,
		[PassParameters, VertexShader, PixelShader, TargetSize, Count, bShaded, Placement = ToVector(Picture.Placement), SourcePlacement = ToVector(Picture.SourcePlacement),
			ColorScale = Picture.ColorScale, Blend = Picture.Blend, bScissor = Picture.bScissor, Scissor = Picture.Scissor](FRDGAsyncTask, FRHICommandList& RHICmdList)
		{
			RHICmdList.SetViewport(0.0f, 0.0f, 0.0f, static_cast<float>(TargetSize.X), static_cast<float>(TargetSize.Y), 1.0f);
			if (bScissor)
			{
				RHICmdList.SetScissorRect(true, Scissor.X, Scissor.Y, Scissor.X + Scissor.Width, Scissor.Y + Scissor.Height);
			}
			FGraphicsPipelineStateInitializer State;
			RHICmdList.ApplyCachedRenderTargets(State);
			State.BlendState = Blend == Weltall::EFieldPictureBlend::Add ? TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_One>::GetRHI()
				: Blend == Weltall::EFieldPictureBlend::Average ? TStaticBlendState<CW_RGB, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha>::GetRHI()
				: TStaticBlendState<CW_RGB>::GetRHI();
			State.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
			State.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
			State.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
			State.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
			State.BoundShaderState.PixelShaderRHI = PixelShader.GetPixelShader();
			State.PrimitiveType = PT_TriangleList;
			SetGraphicsPipelineState(RHICmdList, State, 0);
			FFieldPictureVS::FParameters VertexParameters;
			VertexParameters.Vertices = PassParameters->Vertices;
			VertexParameters.Placement = Placement;
			VertexParameters.SourcePlacement = SourcePlacement;
			VertexParameters.TargetSize = FVector2f(TargetSize.X, TargetSize.Y);
			VertexParameters.Shades = PassParameters->Shades;
			VertexParameters.bShaded = bShaded ? 1u : 0u;
			SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), VertexParameters);
			FFieldPicturePS::FParameters PixelParameters;
			PixelParameters.Source = PassParameters->Source;
			PixelParameters.SourceSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
			PixelParameters.ColorScale = ColorScale;
			PixelParameters.bBlackIsTransparent = Blend == Weltall::EFieldPictureBlend::OpaqueBlackTransparent ? 1u : 0u;
			PixelParameters.OutputAlpha = Blend == Weltall::EFieldPictureBlend::Average ? 0.5f : 1.0f;
			SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), PixelParameters);
			RHICmdList.DrawPrimitive(0, Count / 3, 1);
		});
}
