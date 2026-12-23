// A triangle over the whole of the target, for the passes whose pixel shader does all the drawing.

float4 MainVS(uint VertexId : SV_VertexID) : SV_Position
{
	const float2 Corner = float2((VertexId << 1) & 2, VertexId & 2);
	return float4(Corner.x * 2.0 - 1.0, 1.0 - Corner.y * 2.0, 0.0, 1.0);
}
