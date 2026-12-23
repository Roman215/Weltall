#include "Rendering/DrawListRendering.h"

#include "CommonRenderResources.h"
#include "DrawListShaders.h"
#include "PipelineStateCache.h"
#include "Presentation/DrawListBatch.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/VramTexture.h"

namespace
{
	/**
	 * The GPU's blend modes as blend states; the pixel shader scales the new pixel for B + F / 4 and outputs alpha 0.5 for averaging. A
	 * finer font's letters cover their edges' pixels in part (bPartial), so what replaces a pixel does it by its alpha.
	 */
	FRHIBlendState* BlendStateOf(const Weltall::FDrawListRun& Run, bool bPartial)
	{
		switch (Weltall::BlendOf(Run))
		{
		case Weltall::EDrawListBlend::Replace:
			return bPartial ? TStaticBlendState<CW_RGB, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha>::GetRHI() : TStaticBlendState<CW_RGB>::GetRHI();
		case Weltall::EDrawListBlend::Average:
			return TStaticBlendState<CW_RGB, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha>::GetRHI();
		case Weltall::EDrawListBlend::Subtract:
			return TStaticBlendState<CW_RGB, BO_ReverseSubtract, BF_One, BF_One>::GetRHI();
		default:
			return TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_One>::GetRHI();
		}
	}

	BEGIN_SHADER_PARAMETER_STRUCT(FScreenDrawPassParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FScreenVertex>, Vertices)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
}

void AddDrawListPasses(FRDGBuilder& GraphBuilder, const FVramTexture& Vram, const FDrawListFrame& Frame, FRDGTextureRef Output, const FIntRect& ScreenRect,
	Weltall::FScreenSize Screen)
{
	if (Frame.Latest == nullptr || Frame.Latest->Primitives.empty())
	{
		return;
	}
	const FIntPoint TargetSize = Output->Desc.Extent;
	const Weltall::FDrawListTarget Target{TargetSize.X, TargetSize.Y, {ScreenRect.Min.X, ScreenRect.Min.Y, ScreenRect.Width(), ScreenRect.Height()}, Screen};
	// The batch lives as long as the graph: its vertices are the buffer's data, not copied.
	Weltall::FDrawListBatch& Batch = *GraphBuilder.AllocObject<Weltall::FDrawListBatch>();
	Weltall::BuildDrawListBatch(Frame, Target, Batch);
	if (Batch.Vertices.empty())
	{
		return;
	}

	const uint32 Written = static_cast<uint32>(Batch.Vertices.size());
	FRDGBufferRef VertexBuffer = CreateStructuredBuffer(GraphBuilder, TEXT("ScreenDrawVertices"), sizeof(Weltall::FDrawListVertex), Written, Batch.Vertices.data(),
		Written * sizeof(Weltall::FDrawListVertex), ERDGInitialDataFlags::NoCopy);
	FScreenDrawPassParameters* PassParameters = GraphBuilder.AllocParameters<FScreenDrawPassParameters>();
	PassParameters->Vertices = GraphBuilder.CreateSRV(VertexBuffer);
	PassParameters->RenderTargets[0] = FRenderTargetBinding(Output, ERenderTargetLoadAction::ELoad);

	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	TShaderMapRef<FScreenDrawListVS> VertexShader(ShaderMap);
	TShaderMapRef<FScreenDrawListPS> PixelShader(ShaderMap);
	const FVector4f Placement(ScreenRect.Min.X, ScreenRect.Min.Y, ScreenRect.Width(), ScreenRect.Height());
	// As on a television, nothing shows above or below the screen's rows; a fill wider than the screen still reaches across.
	const Weltall::FDisplayRect RowsRect = Weltall::DrawListRows(Target);
	const FIntRect Rows(RowsRect.X, RowsRect.Y, RowsRect.X + RowsRect.Width, RowsRect.Y + RowsRect.Height);
	const FVector2f ScreenSize(Screen.Width, Screen.Height);
	FRHITexture* VramUnits = Vram.Texture();
	const FTextureReplacementResources Replacements = Vram.Replacements();
	const FVramTexture::FGlyphs Glyphs = Vram.Glyphs();
	const std::vector<Weltall::FDrawListRun>& Runs = Batch.Runs;

	GraphBuilder.AddPass(RDG_EVENT_NAME("ScreenDrawList"), PassParameters, ERDGPassFlags::Raster,
		[PassParameters, &Runs, VertexShader, PixelShader, TargetSize, Rows, Placement, ScreenSize, VramUnits, Replacements, Glyphs](FRDGAsyncTask, FRHICommandList& RHICmdList)
		{
			RHICmdList.SetViewport(0.0f, 0.0f, 0.0f, static_cast<float>(TargetSize.X), static_cast<float>(TargetSize.Y), 1.0f);
			RHICmdList.SetScissorRect(true, Rows.Min.X, Rows.Min.Y, Rows.Max.X, Rows.Max.Y);
			FScreenDrawListVS::FParameters VertexParameters;
			VertexParameters.Vertices = PassParameters->Vertices;
			VertexParameters.ScreenRect = Placement;
			VertexParameters.ScreenSize = ScreenSize;
			VertexParameters.TargetSize = FVector2f(TargetSize.X, TargetSize.Y);
			for (const Weltall::FDrawListRun& Run : Runs)
			{
				FGraphicsPipelineStateInitializer State;
				RHICmdList.ApplyCachedRenderTargets(State);
				State.BlendState = BlendStateOf(Run, Glyphs.Scale != 0);
				State.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
				State.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
				State.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
				State.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
				State.BoundShaderState.PixelShaderRHI = PixelShader.GetPixelShader();
				State.PrimitiveType = PT_TriangleList;
				SetGraphicsPipelineState(RHICmdList, State, 0);
				VertexParameters.FirstVertex = Run.FirstVertex;
				SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), VertexParameters);
				FScreenDrawListPS::FParameters PixelParameters;
				PixelParameters.Vram = VramUnits;
				// Without a finer font nothing reads its textures, which must be bound all the same.
				PixelParameters.GlyphMarks = Glyphs.Scale != 0 ? Glyphs.Marks : VramUnits;
				PixelParameters.GlyphSheet = Glyphs.Scale != 0 ? Glyphs.Sheet : GBlackTexture->TextureRHI.GetReference();
				PixelParameters.GlyphSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
				PixelParameters.GlyphScale = Glyphs.Scale;
				PixelParameters.Replacements = TextureReplacementParameters(Replacements);
				PixelParameters.ScreenRect = Placement;
				PixelParameters.ScreenSize = ScreenSize;
				PixelParameters.DrawPass = static_cast<uint32>(Run.Pass);
				PixelParameters.ColorScale = Weltall::ColorScaleOf(Run);
				PixelParameters.OutputAlpha = Weltall::OutputAlphaOf(Run);
				PixelParameters.AddsColor = Weltall::AddsColor(Run) ? 1 : 0;
				SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), PixelParameters);
				RHICmdList.DrawPrimitive(0, Run.VertexCount / 3, 1);
			}
		});
}
