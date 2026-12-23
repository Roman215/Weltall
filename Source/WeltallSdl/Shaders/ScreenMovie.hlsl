// The movie picture's pixel shader (ScreenMovieRules.ush, whose resources ScreenMovie.usf explains) for SDL's GPU API.

#include "SdlBindings.hlsli"

SDL_PIXEL_TEXTURE(float, Luma, 0);
SDL_PIXEL_TEXTURE(float2, Chroma, 1);
SDL_PIXEL_TEXTURE(float4, Subtitle, 2);

cbuffer FParameters : register(b0, space3)
{
	float4 ScreenRect;
	float4 Placement;
	float2 ScreenSize;
	float2 PictureSize;
};

#include "ScreenMovieRules.ush"
