// The movie upscaler's steps (MovieUpscaleRules.ush, whose resources MovieUpscale.usf explains) for SDL's GPU API: every
// step has the same slots, each reading its share of them.

#include "SdlBindings.hlsli"

SDL_PIXEL_TEXTURE(int, Luma, 0);
SDL_PIXEL_TEXTURE(int4, Chroma, 1);
SDL_PIXEL_TEXTURE(int4, Image, 2);
SDL_PIXEL_TEXTURE(int, Strength, 3);
SDL_PIXEL_TEXTURE(float4, Subtitle, 4);

cbuffer FParameters : register(b0, space3)
{
	int2 ImageSize;
	int NoiseFloor;
	int ChromaNoise;
	int4 DisplayRect;
	int4 Placement;
	int2 Direction;
	int2 ScreenSize;
};

#include "MovieUpscaleRules.ush"
