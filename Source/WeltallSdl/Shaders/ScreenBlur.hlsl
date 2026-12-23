// Blurs a picture as the PlayStation's 2 x 2 means do (ScreenBlurRules.ush) for SDL's GPU API.

#include "SdlBindings.hlsli"

SDL_PIXEL_TEXTURE(float4, Source, 0);
#define LinearClamp SourceSampler

cbuffer FBlurParameters : register(b0, space3)
{
	// The picture's area in the source: its first and last pixel centres, in texture coordinates.
	float4 AreaUv;
	// The source's size in its pixels.
	float2 SourceSize;
	// One pixel of the original's screen, in the source's pixels.
	float Step;
};

#include "ScreenBlurRules.ush"

float4 MainPS(float4 Position : SV_Position) : SV_Target0
{
	return BlurredPixel(Position.xy);
}
