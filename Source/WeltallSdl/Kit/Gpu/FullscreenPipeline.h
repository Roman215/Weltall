#pragma once

#include "Kit/Gpu/Gpu.h"
#include "Kit/Gpu/GpuResource.h"

namespace SdlKit
{
	/**
	 * A pipeline whose pixel shader draws every pixel of its viewport and scissor (Fullscreen.hlsl's triangle) into a target
	 * of Format, opaque where Blend says nothing else; empty when it cannot be made (SDL_GetError says why). Drawn as three
	 * vertices with nothing bound for them.
	 */
	FGpuPipeline MakeFullscreenPipeline(SDL_GPUDevice* Device, const FShaderCode& PixelShader, const FShaderBindings& PixelBindings, SDL_GPUTextureFormat Format,
		const SDL_GPUColorTargetBlendState& Blend = {});
}
