// Brings a drawn scene into the output (SceneResolveRules.ush) for SDL's GPU API, over the pixels the viewport covers.

#include "SdlBindings.hlsli"
#include "SceneResolveRules.ush"

SDL_PIXEL_TEXTURE(float4, Scene, 0);

cbuffer FResolveParameters : register(b0, space3)
{
	// Where the area starts in the output, and how many scene pixels across each output pixel averages.
	int2 AreaOrigin;
	int Factor;
};

float4 MainPS(float4 Position : SV_Position) : SV_Target0
{
	return float4(AverageScenePixels(Scene, (int2(Position.xy) - AreaOrigin) * Factor, Factor), 1.0);
}
