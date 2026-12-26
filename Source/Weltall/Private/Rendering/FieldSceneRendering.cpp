#include "Rendering/FieldSceneRendering.h"

#include "CommonRenderResources.h"
#include "FieldSceneShaders.h"
#include "PipelineStateCache.h"
#include "PixelShaderUtils.h"
#include "RHI.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/FieldPictureRendering.h"
#include "Rendering/VramTexture.h"
#include "Scene/ScenePasses.h"

namespace
{
	/** The GPU's blend modes; the pixel shader scales the new pixel for B + F / 4 and outputs alpha 0.5 for averaging. */
	FRHIBlendState* BlendStateOf(Weltall::ESceneBlend Blend)
	{
		switch (Blend)
		{
		case Weltall::ESceneBlend::None:
			return TStaticBlendState<CW_NONE>::GetRHI();
		case Weltall::ESceneBlend::Average:
			return TStaticBlendState<CW_RGB, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha>::GetRHI();
		case Weltall::ESceneBlend::Add:
			return TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_One>::GetRHI();
		case Weltall::ESceneBlend::Subtract:
			return TStaticBlendState<CW_RGB, BO_ReverseSubtract, BF_One, BF_One>::GetRHI();
		default:
			return TStaticBlendState<CW_RGB>::GetRHI();
		}
	}

	ECompareFunction CompareOf(Weltall::ESceneCompare Compare)
	{
		switch (Compare)
		{
		case Weltall::ESceneCompare::GreaterEqual:
			return CF_GreaterEqual;
		case Weltall::ESceneCompare::Equal:
			return CF_Equal;
		case Weltall::ESceneCompare::NotEqual:
			return CF_NotEqual;
		default:
			return CF_Always;
		}
	}

	EStencilOp StencilOf(Weltall::ESceneStencil Drawn)
	{
		return Drawn == Weltall::ESceneStencil::Replace ? SO_Replace : Drawn == Weltall::ESceneStencil::Zero ? SO_Zero : SO_Keep;
	}

	/** The depth and stencil states the scenes' draws have asked for, each made the first time. Rendering thread. */
	class FSceneDepthStates : public FRenderResource
	{
	public:
		FRHIDepthStencilState* Get(const Weltall::FSceneDepthState& State)
		{
			FDepthStencilStateRHIRef& Made = States.FindOrAdd(State.Key());
			if (!Made.IsValid())
			{
				const ECompareFunction Stencil = CompareOf(State.Stencil);
				const EStencilOp Drawn = StencilOf(State.Drawn);
				Made = RHICreateDepthStencilState(FDepthStencilStateInitializerRHI(State.bDepthWrite, CompareOf(State.Depth), State.bStencil, Stencil, SO_Keep, SO_Keep, Drawn,
					State.bStencil, Stencil, SO_Keep, SO_Keep, Drawn, State.StencilReads, State.StencilWrites));
			}
			return Made;
		}

		virtual void ReleaseRHI() override { States.Empty(); }

	private:
		TMap<uint32, FDepthStencilStateRHIRef> States;
	};

	TGlobalResource<FSceneDepthStates> SceneDepthStates;

	BEGIN_SHADER_PARAMETER_STRUCT(FFieldScenePassParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FFieldCorner>, Corners)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FFieldCorner>, DynamicCorners)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, Order)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, Objects)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint4>, Colors)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FFieldPolygon>, Polygons)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FFieldPolygon>, DynamicPolygons)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<uint>, Upscaled4)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<uint>, Upscaled8)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()

	template <typename TElement>
	FRDGBufferSRVRef Upload(FRDGBuilder& GraphBuilder, const TCHAR* Name, const std::vector<TElement>& Data)
	{
		static const TElement Empty{};
		const uint32 Count = FMath::Max(static_cast<uint32>(Data.size()), 1u);
		return GraphBuilder.CreateSRV(CreateStructuredBuffer(GraphBuilder, Name, sizeof(TElement), Count, Data.empty() ? &Empty : Data.data(), sizeof(TElement) * Count));
	}

	FRDGBufferRef Register(FRDGBuilder& GraphBuilder, TRefCountPtr<FRDGPooledBuffer>& Pooled, const TCHAR* Name, uint32 Stride, uint32 Count, const void* Data)
	{
		if (Pooled.IsValid())
		{
			return GraphBuilder.RegisterExternalBuffer(Pooled);
		}
		FRDGBufferRef Buffer = CreateStructuredBuffer(GraphBuilder, Name, Stride, FMath::Max(Count, 1u), Data, Stride * Count);
		Pooled = GraphBuilder.ConvertToExternalBuffer(Buffer);
		return Buffer;
	}
}

FRDGBufferRef FFieldSceneMesh::CornerBuffer(FRDGBuilder& GraphBuilder) const
{
	return Register(GraphBuilder, PooledCorners, TEXT("FieldSceneCorners"), sizeof(Weltall::FFieldSceneCorner), Corners(), CornerList().data());
}

FRDGBufferRef FFieldSceneMesh::PolygonBuffer(FRDGBuilder& GraphBuilder) const
{
	return Register(GraphBuilder, PooledPolygons, TEXT("FieldScenePolygons"), sizeof(Weltall::FFieldScenePolygonState), Polygons(), States().data());
}

namespace
{
	/** A draw and the depth and stencil state made for it. */
	struct FStatedDraw
	{
		Weltall::FSceneRunDraw Run;
		FRHIDepthStencilState* DepthState = nullptr;
	};

	/** The buffers every pass of a frame's scene reads. */
	struct FSceneBuffers
	{
		FRDGBufferSRVRef Corners = nullptr;
		FRDGBufferSRVRef Polygons = nullptr;
		FRDGBufferSRVRef DynamicCorners = nullptr;
		FRDGBufferSRVRef DynamicPolygons = nullptr;
		FRDGBufferSRVRef Order = nullptr;
		FRDGBufferSRVRef Objects = nullptr;
		FRDGBufferSRVRef Colors = nullptr;
	};

	/** The frame's buffers for a target of Size: a scene staged before a picture stretched across its width (Weltall::StretchFieldPictureScene). */
	FSceneBuffers UploadSceneBuffers(FRDGBuilder& GraphBuilder, const FFieldSceneMesh& Mesh, const Weltall::FFieldSceneDraw& Draw, FIntPoint Size)
	{
		FSceneBuffers Buffers;
		Buffers.Corners = GraphBuilder.CreateSRV(Mesh.CornerBuffer(GraphBuilder));
		Buffers.Polygons = GraphBuilder.CreateSRV(Mesh.PolygonBuffer(GraphBuilder));
		std::vector<Weltall::FFloat4> StretchedObjects;
		std::vector<Weltall::FFieldSceneCorner> StretchedCorners;
		const bool bStretched = Weltall::StretchFieldPictureScene(Draw, Weltall::FieldPictureStretchFactor(Size.X, Size.Y), StretchedObjects, StretchedCorners);
		Buffers.DynamicCorners = Upload(GraphBuilder, TEXT("FieldSceneDynamicCorners"), bStretched ? StretchedCorners : Draw.DynamicCorners);
		Buffers.DynamicPolygons = Upload(GraphBuilder, TEXT("FieldSceneDynamicPolygons"), Draw.DynamicPolygons);
		Buffers.Order = Upload(GraphBuilder, TEXT("FieldSceneOrder"), Draw.Order);
		Buffers.Objects = Upload(GraphBuilder, TEXT("FieldSceneObjects"), bStretched ? StretchedObjects : Draw.Objects);
		Buffers.Colors = Upload(GraphBuilder, TEXT("FieldSceneColors"), Draw.Colors);
		return Buffers;
	}

	/**
	 * Draws Runs [First, End) of a frame's scene into Viewport of Color (resolved into Resolved when multisampled), cleared
	 * first or over what it holds.
	 */
	void AddSceneRuns(FRDGBuilder& GraphBuilder, const FFieldSceneMesh& Mesh, const FVramTexture& Vram, const Weltall::FFieldSceneDraw& Draw, const FSceneBuffers& Buffers,
		FRDGTextureRef Color, FRDGTextureRef Resolved, const FIntRect& Viewport, bool bClear, int32 First, int32 End, const FIntRect* Scissor)
	{
		const FIntPoint Size = Viewport.Size();
		const uint8 Samples = static_cast<uint8>(Color->Desc.NumSamples);
		FFieldScenePassParameters* PassParameters = GraphBuilder.AllocParameters<FFieldScenePassParameters>();
		PassParameters->Corners = Buffers.Corners;
		PassParameters->Polygons = Buffers.Polygons;
		PassParameters->DynamicCorners = Buffers.DynamicCorners;
		PassParameters->DynamicPolygons = Buffers.DynamicPolygons;
		PassParameters->Order = Buffers.Order;
		PassParameters->Objects = Buffers.Objects;
		PassParameters->Colors = Buffers.Colors;
		const ERenderTargetLoadAction Load = bClear ? ERenderTargetLoadAction::EClear : ERenderTargetLoadAction::ELoad;
		PassParameters->RenderTargets[0] = FRenderTargetBinding(Color, Samples > 1 ? Resolved : nullptr, Load);
		if (Draw.bDepthBuffer)
		{
			// Nothing reads it after the pass: a GPU that draws in tiles then never writes it to memory.
			FRDGTextureRef Depth = GraphBuilder.CreateTexture(FRDGTextureDesc::Create2D(Color->Desc.Extent, PF_DepthStencil, FClearValueBinding::DepthZero,
				TexCreate_DepthStencilTargetable | TexCreate_Memoryless, 1, Samples), TEXT("FieldSceneDepth"));
			PassParameters->RenderTargets.DepthStencil = FDepthStencilBinding(Depth, ERenderTargetLoadAction::EClear, ERenderTargetLoadAction::EClear,
				FExclusiveDepthStencil::DepthWrite_StencilWrite);
		}

		const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
		TShaderMapRef<FFieldSceneVS> VertexShader(ShaderMap);
		const FTextureReplacementResources Replacements = Vram.Replacements();
		EFieldTextureFilter Filter = Draw.Filter;
		EFieldTextureFilter SpriteFilter = Draw.SpriteFilter;
		if (Weltall::UpscalesTextures(Filter, SpriteFilter))
		{
			const FVramTexture::FUpscaled Upscaled = Vram.Upscaled(GraphBuilder);
			PassParameters->Upscaled4 = Upscaled.Indexed4;
			PassParameters->Upscaled8 = Upscaled.Indexed8;
			if (Upscaled.Indexed4 == nullptr)
			{
				// A VRAM not set to upscale (FVramTexture::SetUpscaled) is drawn crisp.
				Filter = Filter == EFieldTextureFilter::Upscaled ? EFieldTextureFilter::Crisp : Filter;
				SpriteFilter = SpriteFilter == EFieldTextureFilter::Upscaled ? EFieldTextureFilter::Crisp : SpriteFilter;
			}
		}
		const Weltall::FScenePixelShader Needed = Weltall::ScenePixelShader(Filter, SpriteFilter, Replacements.ViewCount != 0);
		FFieldScenePS::FPermutationDomain Permutation;
		Permutation.Set<FFieldScenePS::FPerSampleTexels>(Samples == Weltall::ScenePasses::MsaaSamples);
		Permutation.Set<FFieldScenePS::FReplacedTexels>(Needed.bReplaced);
		Permutation.Set<FFieldScenePS::FFilteredTexels>(Needed.bFiltered);
		Permutation.Set<FFieldScenePS::FUpscaledTexels>(Needed.bUpscaled);
		TShaderMapRef<FFieldScenePS> PixelShader(ShaderMap, Permutation);
		Permutation.Set<FFieldScenePS::FEarlyTests>(true);
		TShaderMapRef<FFieldScenePS> EarlyPixelShader(ShaderMap, Permutation);
		FFieldScenePS::FPermutationDomain DepthOnly;
		DepthOnly.Set<FFieldScenePS::FDepthOnly>(true);
		TShaderMapRef<FFieldScenePS> DepthPixelShader(ShaderMap, DepthOnly);
		const Weltall::FFloat2 Projection = Weltall::SceneProjectionScale(Draw, Size.X, Size.Y);
		const FVector2f ProjectionScale(Projection.X, Projection.Y);
		FRHITexture* VramUnits = Vram.Texture();
		TArray<FStatedDraw, SceneRenderingAllocator>* Draws = GraphBuilder.AllocObject<TArray<FStatedDraw, SceneRenderingAllocator>>();
		for (const Weltall::FSceneRunDraw& Run : Weltall::SceneRunDraws(Draw, First, End))
		{
			Draws->Add({Run, SceneDepthStates.Get(Run.Depth)});
		}
		const uint32 StaticCorners = Mesh.Corners();
		const uint32 StaticPolygons = Mesh.Polygons();
		const bool bScissor = Scissor != nullptr;
		const FIntRect ScissorRect = bScissor ? *Scissor : FIntRect();
		const FVector3f FloorUp(Draw.FloorUp.X, Draw.FloorUp.Y, Draw.FloorUp.Z);
		const FVector4f TickDepth = ToVector(Draw.TickDepth);

		GraphBuilder.AddPass(RDG_EVENT_NAME("FieldScene"), PassParameters, ERDGPassFlags::Raster,
			[PassParameters, Draws, VertexShader, PixelShader, EarlyPixelShader, DepthPixelShader, Viewport, ProjectionScale, VramUnits, Filter, SpriteFilter,
				StaticCorners, StaticPolygons, bScissor, ScissorRect, FloorUp, TickDepth, Replacements](FRDGAsyncTask, FRHICommandList& RHICmdList)
			{
				RHICmdList.SetViewport(static_cast<float>(Viewport.Min.X), static_cast<float>(Viewport.Min.Y), 0.0f, static_cast<float>(Viewport.Max.X),
					static_cast<float>(Viewport.Max.Y), 1.0f);
				if (bScissor)
				{
					RHICmdList.SetScissorRect(true, ScissorRect.Min.X, ScissorRect.Min.Y, ScissorRect.Max.X, ScissorRect.Max.Y);
				}
				FFieldSceneVS::FParameters VertexParameters;
				VertexParameters.Corners = PassParameters->Corners;
				VertexParameters.DynamicCorners = PassParameters->DynamicCorners;
				VertexParameters.Order = PassParameters->Order;
				VertexParameters.Objects = PassParameters->Objects;
				VertexParameters.Colors = PassParameters->Colors;
				VertexParameters.Polygons = PassParameters->Polygons;
				VertexParameters.DynamicPolygons = PassParameters->DynamicPolygons;
				VertexParameters.StaticCorners = StaticCorners;
				VertexParameters.StaticPolygons = StaticPolygons;
				VertexParameters.ProjectionScale = ProjectionScale;
				VertexParameters.NearPlane = Weltall::ScenePasses::NearPlane;
				VertexParameters.TickDepth = TickDepth;
				VertexParameters.FloorUp = FloorUp;
				VertexParameters.Replacements = TextureReplacementParameters(Replacements);
				for (const auto& [Run, DepthState] : *Draws)
				{
					const TShaderMapRef<FFieldScenePS>& Pixels = Run.bWhole ? DepthPixelShader : Run.Depth.IsWriting() ? PixelShader : EarlyPixelShader;
					FGraphicsPipelineStateInitializer State;
					RHICmdList.ApplyCachedRenderTargets(State);
					State.BlendState = BlendStateOf(Run.Blend);
					State.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
					State.DepthStencilState = DepthState;
					State.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
					State.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
					State.BoundShaderState.PixelShaderRHI = Pixels.GetPixelShader();
					State.PrimitiveType = PT_TriangleList;
					SetGraphicsPipelineState(RHICmdList, State, Run.StencilReference);
					VertexParameters.FirstVertex = Run.FirstVertex;
					// The depth alone draws no texel.
					VertexParameters.Replacements.ReplacementCount = Run.bWhole ? 0 : Replacements.ViewCount;
					VertexParameters.EntryMargin = Run.EntryMargin;
					VertexParameters.SlopeMargin = Run.bSlopeMargin ? 1u : 0u;
					VertexParameters.ShadowHeights = FVector2f(Run.ShadowHeights.X, Run.ShadowHeights.Y);
					SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), VertexParameters);
					if (!Run.bWhole)
					{
						FFieldScenePS::FParameters PixelParameters;
						PixelParameters.Vram = VramUnits;
						PixelParameters.Replacements = TextureReplacementParameters(Replacements);
						PixelParameters.Upscaled4 = PassParameters->Upscaled4 != nullptr ? PassParameters->Upscaled4->GetRHI() : VramUnits;
						PixelParameters.Upscaled8 = PassParameters->Upscaled8 != nullptr ? PassParameters->Upscaled8->GetRHI() : VramUnits;
						PixelParameters.DrawPass = Run.Pass;
						PixelParameters.Filter = static_cast<uint32>(Filter);
						PixelParameters.SpriteFilter = static_cast<uint32>(SpriteFilter);
						PixelParameters.ColorScale = Run.ColorScale;
						PixelParameters.OutputAlpha = Run.OutputAlpha;
						SetShaderParameters(RHICmdList, Pixels, Pixels.GetPixelShader(), PixelParameters);
					}
					RHICmdList.DrawPrimitive(0, Run.VertexCount / 3, 1);
				}
			});
	}

	/** A target of the scene; with bOnePass, one whose samples nothing reads after the pass that resolves them. */
	FRDGTextureRef CreateSceneColor(FRDGBuilder& GraphBuilder, const Weltall::FFieldSceneDraw& Draw, FIntPoint Size, uint8 Samples, bool bOnePass, const TCHAR* Name)
	{
		const ETextureCreateFlags Kept = bOnePass && Samples > 1 ? TexCreate_Memoryless : TexCreate_ShaderResource;
		return GraphBuilder.CreateTexture(FRDGTextureDesc::Create2D(Size, PF_B8G8R8A8, FClearValueBinding(FLinearColor(Draw.Background.X, Draw.Background.Y, Draw.Background.Z)),
			TexCreate_RenderTargetable | Kept, 1, Samples), Name);
	}

	FRDGTextureRef CreateResolved(FRDGBuilder& GraphBuilder, const Weltall::FFieldSceneDraw& Draw, FIntPoint Size, const TCHAR* Name)
	{
		return GraphBuilder.CreateTexture(FRDGTextureDesc::Create2D(Size, PF_B8G8R8A8, FClearValueBinding(FLinearColor(Draw.Background.X, Draw.Background.Y, Draw.Background.Z)),
			TexCreate_ResolveTargetable | TexCreate_ShaderResource), Name);
	}
}

void AddFieldScenePasses(FRDGBuilder& GraphBuilder, const FFieldSceneMesh& Mesh, const FVramTexture& Vram, const Weltall::FFieldSceneDraw& Draw,
	FRDGTextureRef Output, const FIntRect& Area)
{
	if (Area.Width() <= 0 || Area.Height() <= 0)
	{
		return;
	}
	const int32 Factor = Draw.AntiAliasing == EFieldAntiAliasing::Supersampling ? Weltall::ScenePasses::SupersamplingFactor : 1;
#if PLATFORM_ANDROID
	const FTCHARToUTF8 Adapter(*GRHIAdapterName);
	const uint8 Samples = static_cast<uint8>(Weltall::SceneSamples(Draw.AntiAliasing, std::string_view(Adapter.Get(), Adapter.Length())));
#else
	const uint8 Samples = static_cast<uint8>(Weltall::SceneSamples(Draw.AntiAliasing));
#endif
	const FIntPoint Size = Area.Size() * Factor;
	const FSceneBuffers Buffers = UploadSceneBuffers(GraphBuilder, Mesh, Draw, Size);
	const FIntRect Target(FIntPoint::ZeroValue, Size);

	const Weltall::FDisplayRect Drawn = Weltall::SceneScissor(Draw, Size.X, Size.Y);
	const FIntRect Scissor(Drawn.X, Drawn.Y, Drawn.X + Drawn.Width, Drawn.Y + Drawn.Height);
	const FIntRect* Clip = Scissor != Target ? &Scissor : nullptr;

	FRDGTextureRef Color = CreateSceneColor(GraphBuilder, Draw, Size, Samples, !Draw.bWave, TEXT("FieldSceneColor"));
	FRDGTextureRef Resolved = Samples > 1 ? CreateResolved(GraphBuilder, Draw, Size, TEXT("FieldSceneResolved")) : Color;
	if (!Draw.bWave)
	{
		AddSceneRuns(GraphBuilder, Mesh, Vram, Draw, Buffers, Color, Resolved, Target, true, 0, static_cast<int32>(Draw.Runs.size()), Clip);
	}
	else
	{
		// The scene drawn so far, then drawn again through the wave's grid (and as it is beside it), then the nearer entries over it.
		FRDGTextureRef Waved = Samples > 1 ? CreateResolved(GraphBuilder, Draw, Size, TEXT("FieldSceneWaved"))
										   : CreateSceneColor(GraphBuilder, Draw, Size, 1, false, TEXT("FieldSceneWaved"));
		FRDGTextureRef BeforeWave = Samples > 1 ? CreateSceneColor(GraphBuilder, Draw, Size, Samples, true, TEXT("FieldSceneBeforeWave")) : Waved;
		AddSceneRuns(GraphBuilder, Mesh, Vram, Draw, Buffers, BeforeWave, Waved, Target, true, 0, Draw.WaveRuns, Clip);
		const std::vector<Weltall::FFloat4> Vertices = Weltall::SceneWaveVertices(Draw, Size.X, Size.Y);
		const Weltall::FFloat4 Placement = Weltall::FieldScreenPlacement(Size.X, Size.Y);
		Weltall::FFieldPictureDraw Wave;
		Wave.Vertices = Vertices;
		Wave.Placement = Placement;
		Wave.SourcePlacement = Weltall::FFloat4(Placement.X / Size.X, Placement.Y / Size.Y, Placement.Z / Size.X, Placement.W / Size.Y);
		Wave.bClearFirst = true;
		Wave.bScissor = Clip != nullptr;
		Wave.Scissor = Drawn;
		AddFieldPicturePass(GraphBuilder, Waved, Color, Wave);
		AddSceneRuns(GraphBuilder, Mesh, Vram, Draw, Buffers, Color, Resolved, Target, false, Draw.WaveRuns, static_cast<int32>(Draw.Runs.size()), Clip);
	}

	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	FFieldSceneResolvePS::FParameters* ResolveParameters = GraphBuilder.AllocParameters<FFieldSceneResolvePS::FParameters>();
	ResolveParameters->Scene = Resolved;
	ResolveParameters->AreaOrigin = Area.Min;
	ResolveParameters->Factor = Factor;
	ResolveParameters->RenderTargets[0] = FRenderTargetBinding(Output, ERenderTargetLoadAction::ELoad);
	TShaderMapRef<FFieldSceneResolvePS> ResolveShader(ShaderMap);
	FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("FieldSceneResolve"), ResolveShader, ResolveParameters, Area);
}

void AddFieldSceneOverlayPasses(FRDGBuilder& GraphBuilder, const FFieldSceneMesh& Mesh, const FVramTexture& Vram, const Weltall::FFieldSceneDraw& Draw,
	FRDGTextureRef Output, const FIntRect& Area)
{
	if (Area.Width() <= 0 || Area.Height() <= 0 || Draw.Runs.empty())
	{
		return;
	}
	check(!Draw.bDepthBuffer && !Draw.bWave);
	AddSceneRuns(GraphBuilder, Mesh, Vram, Draw, UploadSceneBuffers(GraphBuilder, Mesh, Draw, Area.Size()), Output, Output, Area, false, 0, static_cast<int32>(Draw.Runs.size()), nullptr);
}
