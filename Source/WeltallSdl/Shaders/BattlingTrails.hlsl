// The arena's demonstration's frame before, drawn under the next (BattlingTrailsRules.ush), for SDL's GPU API.

#include "SdlBindings.hlsli"
#include "BattlingTrailsRules.ush"

SDL_PIXEL_TEXTURE(float4, Source, 0);

float4 MainPS(float4 Position : SV_Position) : SV_Target0
{
	const float3 Five = TrailChannels(Source.Load(int3(Position.xy, 0)).rgb);
	if (all(Five == 0.0))
	{
		discard;
	}
	return float4(DimmedTrail(Five), 1.0);
}
