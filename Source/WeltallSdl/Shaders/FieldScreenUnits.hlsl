// Puts pixels of a picture of the screen into VRAM's units (FieldScreenUnitsRules.ush) for SDL's GPU API, over the rectangle
// the scissor covers.

#include "SdlBindings.hlsli"
#include "FieldScreenUnitsRules.ush"

SDL_PIXEL_TEXTURE(float4, Source, 0);

cbuffer FUnitsParameters : register(b0, space3)
{
	// The rectangle's first unit in VRAM, and the screen's pixel it holds.
	int2 RectStart;
	int2 ScreenOffset;
	// The copy's brightness (128 as shown), and whether there is a picture (none: black).
	uint Brightness;
	uint HasSource;
};

uint MainPS(float4 Position : SV_Position) : SV_Target0
{
	const int2 Pixel = int2(floor(Position.xy)) - RectStart + ScreenOffset;
	return HasSource != 0 && IsOnFieldScreen(Pixel) ? FieldScreenUnit(Source.Load(int3(Pixel, 0)).rgb, Brightness) : 0;
}
