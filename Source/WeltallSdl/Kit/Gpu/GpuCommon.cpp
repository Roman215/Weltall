#include "Kit/Gpu/GpuCommon.h"

#include "Kit/Gpu/GpuTextures.h"

#include <array>

namespace SdlKit
{
	bool FGpuCommon::Create(SDL_GPUDevice* Device)
	{
		const auto Make = [Device](SDL_GPUFilter Filter)
		{
			SDL_GPUSamplerCreateInfo Info{};
			Info.min_filter = Filter;
			Info.mag_filter = Filter;
			Info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
			Info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
			Info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
			Info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
			return FGpuSampler(Device, SDL_CreateGPUSampler(Device, &Info));
		};
		Nearest = Make(SDL_GPU_FILTER_NEAREST);
		Linear = Make(SDL_GPU_FILTER_LINEAR);

		SDL_GPUCommandBuffer* Commands = SDL_AcquireGPUCommandBuffer(Device);
		if (Commands == nullptr)
		{
			return false;
		}
		constexpr std::array<std::byte, 4> Transparent{};
		SDL_GPUCopyPass* Copy = SDL_BeginGPUCopyPass(Commands);
		ClearTexture = MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, 1, Transparent);
		SDL_EndGPUCopyPass(Copy);
		return SDL_SubmitGPUCommandBuffer(Commands) && Nearest && Linear && ClearTexture;
	}
}
