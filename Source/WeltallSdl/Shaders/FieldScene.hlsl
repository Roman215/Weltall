// A 3D scene's drawing (Weltall::FFieldSceneDraw) as SDL's GPU API draws it, by the rules every frontend's scene shader
// shares (FieldSceneRules.ush). Each stage is compiled apart, as their resources' places differ: with FIELD_SCENE_VERTEX or
// FIELD_SCENE_PIXEL, and for a multisampled target PER_SAMPLE_TEXELS too, in the versions FieldSceneRules.ush tells of; or
// FIELD_SCENE_DEPTH, for the depth of polygons without a hole.

#include "SdlBindings.hlsli"
#include "PsxVram.ush"
#include "FieldSceneTypes.ush"

struct FVertexOut
{
	float4 Position : SV_Position;
	float2 TexCoord : TEXCOORD0;
	float3 Color : TEXCOORD1;
	nointerpolation uint4 Polygon : TEXCOORD2;
	nointerpolation uint ColorFlags : TEXCOORD3;
};

#if FIELD_SCENE_VERTEX

// The textures TextureReplacementTables.ush reads, the first of FReplacementTextures::Bindings.
#define REPLACEMENT_TABLES 3
SDL_VERTEX_TEXTURE(uint4, ReplacementViews, 0);
SDL_VERTEX_TEXTURE(uint, ReplacementRegionMaps, 1);
SDL_VERTEX_TEXTURE(uint4, ReplacementRegions, 2);
SDL_VERTEX_BUFFER(FFieldCorner, Corners, 0, REPLACEMENT_TABLES);
SDL_VERTEX_BUFFER(FFieldCorner, DynamicCorners, 1, REPLACEMENT_TABLES);
SDL_VERTEX_BUFFER(uint, Order, 2, REPLACEMENT_TABLES);
// Three rows per object: model space to view space, x right, y down, z ahead.
SDL_VERTEX_BUFFER(float4, Objects, 3, REPLACEMENT_TABLES);
// Per polygon, its corners' colours as 8-bit RGB, the first's top byte COLOR_ flags.
SDL_VERTEX_BUFFER(uint4, Colors, 4, REPLACEMENT_TABLES);
SDL_VERTEX_BUFFER(FFieldPolygon, Polygons, 5, REPLACEMENT_TABLES);
SDL_VERTEX_BUFFER(FFieldPolygon, DynamicPolygons, 6, REPLACEMENT_TABLES);

// FVertexParameters of SceneRenderer.cpp, which says what each is.
cbuffer FVertexParameters : register(b0, space1)
{
	float4 TickDepth;
	float3 FloorUp;
	float NearPlane;
	float2 ProjectionScale;
	float2 ShadowHeights;
	uint StaticCorners;
	uint StaticPolygons;
	uint FirstVertex;
	float EntryMargin;
	uint SlopeMargin;
	// Where the replacement pictures' textures have what (FReplacementParameters).
	uint ReplacementSurfaceShift;
	uint ReplacementMask;
	uint ReplacementCount;
};

#include "TextureReplacementTables.ush"
#include "FieldSceneRules.ush"

FVertexOut MainVS(uint VertexId : SV_VertexID)
{
	FVertexOut Out;
	PlaceFieldSceneCorner(VertexId, Out.Position, Out.TexCoord, Out.Color, Out.Polygon, Out.ColorFlags);
	return Out;
}

#endif

#if FIELD_SCENE_DEPTH

// With nothing to read and no pixel left out, a GPU need not shade them to have their depth.
float4 MainDepthPS() : SV_Target0
{
	return 0.0;
}

#endif

#if FIELD_SCENE_PIXEL

SDL_PIXEL_TEXTURE(uint, Vram, 0);
// VRAM read as 4-bit and as 8-bit indices, upscaled (TextureUpscale.hlsl), for FILTER_UPSCALED.
SDL_PIXEL_TEXTURE(uint, Upscaled4, 1);
SDL_PIXEL_TEXTURE(uint, Upscaled8, 2);
#include "TextureReplacementTextures.hlsli"

cbuffer FPixelParameters : register(b0, space3)
{
	uint DrawPass;
	// The scenery's filter and the characters'.
	uint Filter;
	uint SpriteFilter;
	// A blend mode's share of the new pixel (0.25 for B + F / 4) and the alpha averaging uses.
	float ColorScale;
	float OutputAlpha;
	// Where the replacement pictures' textures have what (FReplacementParameters).
	uint ReplacementSurfaceShift;
	uint ReplacementMask;
	uint ReplacementCount;
};

#include "TextureReplacements.ush"
#include "FieldSceneRules.ush"

#if PER_SAMPLE_TEXELS
float4 SHADER_ENTRY(FVertexOut In, uint Covered : SV_Coverage, out uint Coverage : SV_Coverage) : SV_Target0
{
	return ShadeFieldScenePixel(In.TexCoord, In.Color, In.Polygon, In.ColorFlags, Covered, Coverage);
}
#else
float4 SHADER_ENTRY(FVertexOut In) : SV_Target0
{
	uint Coverage;
	return ShadeFieldScenePixel(In.TexCoord, In.Color, In.Polygon, In.ColorFlags, 1, Coverage);
}
#endif

#endif
