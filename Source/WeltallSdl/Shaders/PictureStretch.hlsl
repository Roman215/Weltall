// Brings a composed picture into the output's area of another size, each pixel the nearest of its own.

#include "SdlBindings.hlsli"

SDL_PIXEL_TEXTURE(float4, Picture, 0);

cbuffer FStretchParameters : register(b0, space3)
{
	float2 AreaOrigin;
	float2 AreaSize;
};

float4 MainPS(float4 Position : SV_Position) : SV_Target0
{
	return float4(Picture.SampleLevel(PictureSampler, (Position.xy - AreaOrigin) / AreaSize, 0).rgb, 1.0);
}
