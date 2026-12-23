#pragma once

#include <SDL3/SDL_gpu.h>

#include <span>

namespace SdlKit
{
	/** A shader stage as the build compiled it (sdlkit_shader), in each format it comes in: SPIR-V for Vulkan, MSL for Metal. */
	struct FShaderCode
	{
		std::span<const unsigned char> Spirv;
		/** MSL source, its last byte the zero that ends it. */
		std::span<const unsigned char> Msl;
		const char* Entry = nullptr;
	};

	/** What a shader stage binds, as SDL counts it. */
	struct FShaderBindings
	{
		Uint32 Samplers = 0;
		Uint32 StorageTextures = 0;
		Uint32 StorageBuffers = 0;
		Uint32 UniformBuffers = 0;
	};

	/** Those formats. */
	inline constexpr SDL_GPUShaderFormat ShaderFormats = SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL;

	/** A device of the platform's GPU API that takes one of ShaderFormats; null when there is none (SDL_GetError says why). */
	SDL_GPUDevice* CreateGpuDevice();

	/** A shader stage in the format Device takes; null when it cannot be made (SDL_GetError says why). */
	SDL_GPUShader* CreateShader(SDL_GPUDevice* Device, const FShaderCode& Code, SDL_GPUShaderStage Stage, const FShaderBindings& Bindings);
}
