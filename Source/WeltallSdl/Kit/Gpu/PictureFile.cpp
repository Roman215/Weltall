#include "Kit/Gpu/PictureFile.h"

#include "Kit/Gpu/GpuTextures.h"

#include <SDL3/SDL_surface.h>

namespace SdlKit
{
	bool SavePicture(SDL_GPUDevice* Device, int Width, int Height, const std::function<void(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target)>& Draw,
		const char* Path)
	{
		constexpr int PixelBytes = 4;
		const FGpuTexture Target = MakeTexture(Device, PictureFormat, Width, Height, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
		SDL_GPUTransferBufferCreateInfo Info{};
		Info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
		Info.size = static_cast<Uint32>(Width) * static_cast<Uint32>(Height) * PixelBytes;
		const FGpuTransferBuffer Download(Device, SDL_CreateGPUTransferBuffer(Device, &Info));
		SDL_GPUCommandBuffer* Commands = Target && Download ? SDL_AcquireGPUCommandBuffer(Device) : nullptr;
		if (Commands == nullptr)
		{
			return false;
		}
		Draw(Commands, Target.Get());
		SDL_GPUCopyPass* Copy = SDL_BeginGPUCopyPass(Commands);
		SDL_GPUTextureRegion Region{};
		Region.texture = Target.Get();
		Region.w = static_cast<Uint32>(Width);
		Region.h = static_cast<Uint32>(Height);
		Region.d = 1;
		SDL_GPUTextureTransferInfo Destination{};
		Destination.transfer_buffer = Download.Get();
		SDL_DownloadFromGPUTexture(Copy, &Region, &Destination);
		SDL_EndGPUCopyPass(Copy);
		SDL_GPUFence* Fence = SDL_SubmitGPUCommandBufferAndAcquireFence(Commands);
		if (Fence == nullptr)
		{
			return false;
		}
		SDL_WaitForGPUFences(Device, true, &Fence, 1);
		SDL_ReleaseGPUFence(Device, Fence);

		void* Pixels = SDL_MapGPUTransferBuffer(Device, Download.Get(), false);
		SDL_Surface* Picture = Pixels != nullptr ? SDL_CreateSurfaceFrom(Width, Height, SDL_PIXELFORMAT_RGBA32, Pixels, Width * PixelBytes) : nullptr;
		const bool bSaved = Picture != nullptr && SDL_SavePNG(Picture, Path);
		SDL_DestroySurface(Picture);
		SDL_UnmapGPUTransferBuffer(Device, Download.Get());
		return bSaved;
	}
}
