#include "Kit/Gpu/Gpu.h"

#include <SDL3/SDL_error.h>

namespace SdlKit
{
	SDL_GPUDevice* CreateGpuDevice()
	{
#ifdef NDEBUG
		constexpr bool bDebug = false;
#else
		constexpr bool bDebug = true;
#endif
		return SDL_CreateGPUDevice(ShaderFormats, bDebug, nullptr);
	}

	SDL_GPUShader* CreateShader(SDL_GPUDevice* Device, const FShaderCode& Code, SDL_GPUShaderStage Stage, const FShaderBindings& Bindings)
	{
		SDL_GPUShaderCreateInfo Info{};
		const SDL_GPUShaderFormat Formats = SDL_GetGPUShaderFormats(Device);
		if ((Formats & SDL_GPU_SHADERFORMAT_SPIRV) != 0)
		{
			Info.format = SDL_GPU_SHADERFORMAT_SPIRV;
			Info.code = Code.Spirv.data();
			Info.code_size = Code.Spirv.size();
		}
		else if ((Formats & SDL_GPU_SHADERFORMAT_MSL) != 0 && !Code.Msl.empty())
		{
			Info.format = SDL_GPU_SHADERFORMAT_MSL;
			Info.code = Code.Msl.data();
			Info.code_size = Code.Msl.size() - 1;
		}
		else
		{
			SDL_SetError("The GPU takes none of the shader formats the program has");
			return nullptr;
		}
		Info.entrypoint = Code.Entry;
		Info.stage = Stage;
		Info.num_samplers = Bindings.Samplers;
		Info.num_storage_textures = Bindings.StorageTextures;
		Info.num_storage_buffers = Bindings.StorageBuffers;
		Info.num_uniform_buffers = Bindings.UniformBuffers;
		return SDL_CreateGPUShader(Device, &Info);
	}
}
