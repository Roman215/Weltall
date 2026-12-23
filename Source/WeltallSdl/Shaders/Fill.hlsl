// One colour over the pixels the viewport and the scissor cover, for SDL's GPU API.

cbuffer FFillParameters : register(b0, space3)
{
	float4 Color;
};

float4 MainPS() : SV_Target0
{
	return Color;
}
