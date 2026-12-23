// A screen's 2D layer as SDL's GPU API draws it, by the rules every frontend's draw-list shader shares
// (ScreenDrawListPixel.ush). The vertex shader's uniforms are in space 1.

#include "SdlBindings.hlsli"
#include "PsxVram.ush"
#include "ScreenDrawListRules.ush"

struct FVertexIn
{
	// Game-screen pixels.
	float2 Position : TEXCOORD0;
	// Texel units, rounded down per pixel.
	float2 TexCoord : TEXCOORD1;
	// 0-255 per channel.
	float4 Color : TEXCOORD2;
	// The pixels drawn, in game-screen pixels: left, top, right, bottom (exclusive).
	float4 Clip : TEXCOORD3;
	// Whether it is textured (DRAW_LIST_NO_TEXTURE when not), its flags, its page and CLUT packed, its texels' bounds.
	uint4 Texture : TEXCOORD4;
};

struct FVertexOut
{
	float4 Position : SV_Position;
	noperspective float2 TexCoord : TEXCOORD0;
	noperspective float4 Color : TEXCOORD1;
	nointerpolation float4 Clip : TEXCOORD2;
	nointerpolation uint4 Texture : TEXCOORD3;
};

cbuffer FVertexParameters : register(b0, space1)
{
	// Where the game screen lies in the render target, in its pixels: x, y, width, height.
	float4 VertexScreenRect;
	// The game screen's size in its own pixels, and the target's.
	float2 VertexScreenSize;
	float2 TargetSize;
};

FVertexOut MainVS(FVertexIn In)
{
	const float2 Target = VertexScreenRect.xy + In.Position * VertexScreenRect.zw / VertexScreenSize;
	const float2 Ndc = Target / TargetSize * 2.0 - 1.0;
	FVertexOut Out;
	Out.Position = float4(Ndc.x, -Ndc.y, 0.0, 1.0);
	Out.TexCoord = In.TexCoord;
	Out.Color = In.Color;
	Out.Clip = In.Clip;
	Out.Texture = In.Texture;
	return Out;
}

// VRAM's 16-bit units and its glyphs' marks, read texel by texel: SDL binds a sampler beside them, which nothing filters through.
SDL_PIXEL_TEXTURE(uint, Vram, 0);
SDL_PIXEL_TEXTURE(uint, GlyphMarks, 1);
SDL_PIXEL_TEXTURE(float2, GlyphSheet, 2);
#define GlyphSampler GlyphSheetSampler
#include "TextureReplacementTextures.hlsli"

cbuffer FPixelParameters : register(b0, space3)
{
	float4 PixelScreenRect;
	float2 PixelScreenSize;
	// ScreenDrawListPixel.ush says what each is.
	uint DrawPass;
	float ColorScale;
	float OutputAlpha;
	uint AddsColor;
	// The finer font's texels across one of the game's pixels; 0 where no text has one.
	uint GlyphScale;
	// Where the replacement pictures' textures have what (FReplacementParameters).
	uint ReplacementBlocksAcross;
	uint ReplacementMask;
	uint ReplacementCount;
};

#include "FineGlyphs.ush"
#include "TextureReplacements.ush"
#include "ScreenDrawListPixel.ush"

float4 MainPS(FVertexOut In) : SV_Target0
{
	return ShadeDrawListPixel((In.Position.xy - PixelScreenRect.xy) * PixelScreenSize / PixelScreenRect.zw, In.TexCoord, In.Color, In.Clip, In.Texture);
}
