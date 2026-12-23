// A CRT's passes (CrtRules.ush, whose resources Crt.usf explains) for SDL's GPU API: every pass has the same slots, each
// reading its share of them.

#include "SdlBindings.hlsli"

SDL_PIXEL_TEXTURE(float4, Picture, 0);
SDL_PIXEL_TEXTURE(float4, Lines, 1);
SDL_PIXEL_TEXTURE(float4, Signal, 2);
SDL_PIXEL_TEXTURE(float4, GlowAcross, 3);
SDL_PIXEL_TEXTURE(float4, Glow, 4);

cbuffer FParameters : register(b0, space3)
{
	int2 SourceSize;
	int2 OutputSize;
	float2 AreaMin;
	float2 Curve;
	int2 LinesSize;
	int2 GlowSize;
	float SourceLinePitch;
	float FirstSourceLineTop;
	float LinePitch;
	float FirstLineTop;
	int LineCount;
	int MaskKind;
	int MaskPitch;
	float MaskStrength;
	float LumaSigma;
	float ChromaSigma;
	float GlowSigma;
	float TubeGamma;
	float DisplayGamma;
	float ScanlineStrength;
	float GlowAmount;
	float CornerRadius;
	float Vignette;
};

#include "CrtRules.ush"
