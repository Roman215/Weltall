#pragma once

#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "ShaderParameterStruct.h"
#include "TextureReplacementParameters.h"

class FScreenDrawListVS final : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FScreenDrawListVS);
	SHADER_USE_PARAMETER_STRUCT(FScreenDrawListVS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FScreenVertex>, Vertices)
		SHADER_PARAMETER(FVector4f, ScreenRect)
		SHADER_PARAMETER(FVector2f, ScreenSize)
		SHADER_PARAMETER(FVector2f, TargetSize)
		SHADER_PARAMETER(uint32, FirstVertex)
	END_SHADER_PARAMETER_STRUCT()
};

class FScreenDrawListPS final : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FScreenDrawListPS);
	SHADER_USE_PARAMETER_STRUCT(FScreenDrawListPS, FGlobalShader);


	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )

		SHADER_PARAMETER_TEXTURE(Texture2D<uint>, Vram)
		SHADER_PARAMETER_TEXTURE(Texture2D<uint>, GlyphMarks)
		SHADER_PARAMETER_TEXTURE(Texture2D<float2>, GlyphSheet)
		SHADER_PARAMETER_SAMPLER(SamplerState, GlyphSampler)
		SHADER_PARAMETER(uint32, GlyphScale)
		SHADER_PARAMETER_STRUCT_INCLUDE(FTextureReplacementParameters, Replacements)
		SHADER_PARAMETER(FVector4f, ScreenRect)
		SHADER_PARAMETER(FVector2f, ScreenSize)
		SHADER_PARAMETER(uint32, DrawPass)
		SHADER_PARAMETER(float, ColorScale)
		SHADER_PARAMETER(float, OutputAlpha)
		SHADER_PARAMETER(uint32, AddsColor)
	END_SHADER_PARAMETER_STRUCT()
};
