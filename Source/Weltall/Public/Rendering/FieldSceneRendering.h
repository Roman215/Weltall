#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "RenderGraphResources.h"
#include "RendererInterface.h"
#include "Scene/FieldSceneDraw.h"

class FVramTexture;

// The presentation's options are the player's settings, which the core keeps.
using EFieldSorting = Weltall::EFieldSorting;
using EFieldTextureFilter = Weltall::EFieldTextureFilter;
using EFieldAntiAliasing = Weltall::EFieldAntiAliasing;
using FFieldRenderOptions = Weltall::FFieldRenderOptions;

/** A map's scenery with its buffers on the GPU, made on the rendering thread when first drawn. */
class WELTALL_API FFieldSceneMesh final : public Weltall::FFieldSceneMesh
{
public:
	using Weltall::FFieldSceneMesh::FFieldSceneMesh;
	explicit FFieldSceneMesh(Weltall::FFieldSceneMesh&& Made) : Weltall::FFieldSceneMesh(MoveTemp(Made)) {}

	/** The mesh's buffers in a render graph, made on the first call. Rendering thread only. */
	FRDGBufferRef CornerBuffer(FRDGBuilder& GraphBuilder) const;
	FRDGBufferRef PolygonBuffer(FRDGBuilder& GraphBuilder) const;

private:
	mutable TRefCountPtr<FRDGPooledBuffer> PooledCorners;
	mutable TRefCountPtr<FRDGPooledBuffer> PooledPolygons;
};

/**
 * Adds the passes that draw a field frame into Area of Output: the field's 320 x 224 screen fills
 * the area's height and is widened across to fill its width; the clear colour fills the whole area.
 * Textures come from Vram.
 */
WELTALL_API void AddFieldScenePasses(FRDGBuilder& GraphBuilder, const FFieldSceneMesh& Mesh, const FVramTexture& Vram, const Weltall::FFieldSceneDraw& Draw,
	FRDGTextureRef Output, const FIntRect& Area);

/**
 * Adds the pass that draws a frame's polygons straight over what Area of Output holds, placed as AddFieldScenePasses
 * places them, in the painter's order: what a frame draws in front of a layer drawn after its scene.
 */
WELTALL_API void AddFieldSceneOverlayPasses(FRDGBuilder& GraphBuilder, const FFieldSceneMesh& Mesh, const FVramTexture& Vram, const Weltall::FFieldSceneDraw& Draw,
	FRDGTextureRef Output, const FIntRect& Area);
