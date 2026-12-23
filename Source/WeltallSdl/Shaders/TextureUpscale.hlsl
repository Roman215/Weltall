// The texture upscaler's doubling (TextureUpscaleRules.ush) for SDL's GPU API, drawn over a rectangle of the doubled image:
// the first doubling from VRAM's units, the second from the first's texels.

#include "SdlBindings.hlsli"

// VRAM's units and each unit's edge flags, and the first doubling's texels, which the second doubles.
SDL_PIXEL_TEXTURE(uint, Vram, 0);
SDL_PIXEL_TEXTURE(uint, VramEdges, 1);
SDL_PIXEL_TEXTURE(uint, Doubled, 2);

cbuffer FDoubleParameters : register(b0, space3)
{
	// 4 or 2 texels a unit, and how many times finer than VRAM's reading the image doubled here is (1 or 2).
	uint TexelsPerUnit;
	uint Scale;
};

#include "TextureUpscaleRules.ush"

uint DoublePS(float4 Position : SV_Position) : SV_Target0
{
	return DoubledIndex(int2(Position.xy));
}
