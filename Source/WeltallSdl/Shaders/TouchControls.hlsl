// One control of the touch pad drawn over the display (TouchControlRules.ush, whose parameters TouchControls.usf explains).

#include "SdlBindings.hlsli"

cbuffer FParameters : register(b0, space3)
{
	float2 Centre;
	float Radius;
	uint Kind;
	float2 Knob;
	uint Held;
	float KnobRadius;
	float Opacity;
};

#include "TouchControlRules.ush"

float4 MainPS(float4 Position : SV_Position) : SV_Target0
{
	return ShadeTouchControl(Position.xy);
}
