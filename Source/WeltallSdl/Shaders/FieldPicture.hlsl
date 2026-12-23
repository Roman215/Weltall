// Draws a picture already drawn at the display's resolution again, over triangles (FieldPictureRules.ush), for SDL's GPU API.

#include "SdlBindings.hlsli"
#include "FieldPictureRules.ush"

struct FVertexIn
{
	// Where it is drawn (xy) and which place of the picture it shows (zw).
	float4 Places : TEXCOORD0;
	// Its own modulation of the texels.
	float Shade : TEXCOORD1;
};

struct FVertexOut
{
	float4 Position : SV_Position;
	noperspective float2 Uv : TEXCOORD0;
	noperspective float Shade : TEXCOORD1;
};

cbuffer FVertexParameters : register(b0, space1)
{
	float4 Placement;
	float4 SourcePlacement;
	float2 TargetSize;
};

FVertexOut MainVS(FVertexIn In)
{
	FVertexOut Out;
	Out.Position = FieldPicturePosition(In.Places.xy, Placement, TargetSize);
	Out.Uv = FieldPictureUv(In.Places.zw, SourcePlacement);
	Out.Shade = In.Shade;
	return Out;
}

SDL_PIXEL_TEXTURE(float4, Source, 0);

cbuffer FPixelParameters : register(b0, space3)
{
	// The texels' modulation: brightness / 128.
	float ColorScale;
	// The alpha written, which a picture averaged with what lies behind it blends by.
	float OutputAlpha;
	// An opaque picture lets through its black pixels, as the GPU does its texel 0.
	uint BlackIsTransparent;
};

float4 MainPS(FVertexOut In) : SV_Target0
{
	const float3 Texel = Source.SampleLevel(SourceSampler, In.Uv, 0).rgb;
	if (BlackIsTransparent != 0 && IsPictureBlack(Texel))
	{
		discard;
	}
	return float4(saturate(Texel * ColorScale * In.Shade), OutputAlpha);
}
