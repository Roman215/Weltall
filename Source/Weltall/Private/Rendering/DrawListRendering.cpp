#include "Rendering/DrawListRendering.h"

#include "CommonRenderResources.h"
#include "DrawListShaders.h"
#include "Menu/MenuButtonIcons.h"
#include "PipelineStateCache.h"
#include "Presentation/DrawListBatch.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/DrawListTextures.h"
#include "Rendering/VramTexture.h"

namespace
{
	/** The GPU's blend modes as blend states; the pixel shader scales the new pixel for B + F / 4 and outputs alpha 0.5 for averaging. */
	FRHIBlendState* BlendStateOf(const Weltall::FDrawListRun& Run)
	{
		switch (Weltall::BlendOf(Run))
		{
		case Weltall::EDrawListBlend::Replace:
			return TStaticBlendState<CW_RGB>::GetRHI();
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

	/** Textured primitives take their texels from Layers, or with none from Vram through their pages and CLUTs. */
	void AddPasses(FRDGBuilder& GraphBuilder, const FDrawListTextures* Layers, const FVramTexture* Vram, const FDrawListFrame& Frame, FRDGTextureRef Output,
		const FIntRect& ScreenRect, Weltall::FScreenSize Screen)
	{
		if (Frame.Latest == nullptr || Frame.Latest->Primitives.empty())
		{
			return;
		}
		const FIntPoint TargetSize = Output->Desc.Extent;
		const Weltall::FDrawListTarget Target{TargetSize.X, TargetSize.Y, {ScreenRect.Min.X, ScreenRect.Min.Y, ScreenRect.Width(), ScreenRect.Height()}, Screen};
		// The batch lives as long as the graph: its vertices are the buffer's data, not copied.
		Weltall::FDrawListBatch& Batch = *GraphBuilder.AllocObject<Weltall::FDrawListBatch>();
		Weltall::BuildDrawListBatch(Frame, Target, Layers, Batch);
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
		FScreenDrawListPS::FPermutationDomain Permutation;
		Permutation.Set<FScreenDrawListPS::FRawVram>(Vram != nullptr);
		TShaderMapRef<FScreenDrawListPS> PixelShader(ShaderMap, Permutation);
		const FVector4f Placement(ScreenRect.Min.X, ScreenRect.Min.Y, ScreenRect.Width(), ScreenRect.Height());
		// As on a television, nothing shows above or below the screen's rows; a fill wider than the screen still reaches across.
		const Weltall::FDisplayRect RowsRect = Weltall::DrawListRows(Target);
		const FIntRect Rows(RowsRect.X, RowsRect.Y, RowsRect.X + RowsRect.Width, RowsRect.Y + RowsRect.Height);
		const FVector2f ScreenSize(Screen.Width, Screen.Height);
		FRHITexture* TextureArray = Layers != nullptr ? Layers->TextureArray() : nullptr;
		FRHITexture* VramUnits = Vram != nullptr ? Vram->Texture() : nullptr;
		const FTextureReplacementResources Replacements = Vram != nullptr ? Vram->Replacements() : FTextureReplacementResources{};
		const std::vector<Weltall::FDrawListRun>& Runs = Batch.Runs;

		GraphBuilder.AddPass(RDG_EVENT_NAME("ScreenDrawList"), PassParameters, ERDGPassFlags::Raster,
			[PassParameters, &Runs, VertexShader, PixelShader, TargetSize, Rows, Placement, ScreenSize, TextureArray, VramUnits, Replacements](FRDGAsyncTask, FRHICommandList& RHICmdList)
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
					State.BlendState = BlendStateOf(Run);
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
					PixelParameters.Textures = TextureArray;
					PixelParameters.Vram = VramUnits;
					PixelParameters.Replacements = TextureReplacementParameters(Replacements);
					PixelParameters.ScreenRect = Placement;
					PixelParameters.ScreenSize = ScreenSize;
					PixelParameters.DrawPass = static_cast<uint32>(Run.Pass);
					PixelParameters.ColorScale = Weltall::ColorScaleOf(Run);
					PixelParameters.OutputAlpha = Weltall::OutputAlphaOf(Run);
					SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), PixelParameters);
					RHICmdList.DrawPrimitive(0, Run.VertexCount / 3, 1);
				}
			});
	}
}

void AddDrawListPasses(FRDGBuilder& GraphBuilder, const FDrawListTextures& Textures, const FDrawListFrame& Frame, FRDGTextureRef Output,
	const FIntRect& ScreenRect, Weltall::FScreenSize Screen)
{
	AddPasses(GraphBuilder, &Textures, nullptr, Frame, Output, ScreenRect, Screen);
}

void AddDrawListPasses(FRDGBuilder& GraphBuilder, const FVramTexture& Vram, const FDrawListFrame& Frame, FRDGTextureRef Output, const FIntRect& ScreenRect,
	Weltall::FScreenSize Screen)
{
	AddPasses(GraphBuilder, nullptr, &Vram, Frame, Output, ScreenRect, Screen);
}

void AddIconDrawListPasses(FRDGBuilder& GraphBuilder, const FVramTexture& Vram, const FVramTexture& IconVram, const Weltall::FDrawList& List,
	FRDGTextureRef Output, const FIntRect& ScreenRect, Weltall::FScreenSize Screen)
{
	AddIconDrawListPasses(GraphBuilder, Vram, IconVram, FDrawListFrame{&List, nullptr, nullptr, 1.0f}, Output, ScreenRect, Screen);
}

void AddIconDrawListPasses(FRDGBuilder& GraphBuilder, const FVramTexture& Vram, const FVramTexture& IconVram, const FDrawListFrame& Frame,
	FRDGTextureRef Output, const FIntRect& ScreenRect, Weltall::FScreenSize Screen)
{
	const Weltall::FDrawList& List = *Frame.Latest;
	const auto VramOf = [](const Weltall::FDrawPrimitive& Primitive) { return Primitive.Texture ? Primitive.Texture->Vram : uint16{0}; };
	const std::size_t Count = std::min(Frame.End, List.Primitives.size());
	for (std::size_t First = Frame.First; First < Count;)
	{
		const uint16 Source = VramOf(List.Primitives[First]);
		std::size_t End = First + 1;
		while (End < Count && VramOf(List.Primitives[End]) == Source)
		{
			++End;
		}
		FDrawListFrame Stretch = Frame;
		Stretch.First = First;
		Stretch.End = End;
		AddDrawListPasses(GraphBuilder, Source == Weltall::FMenuButtonIcons::PicturesVram ? IconVram : Vram, Stretch, Output, ScreenRect, Screen);
		First = End;
	}
}
