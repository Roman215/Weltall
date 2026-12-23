#include "Kit/Gpu/GpuBuffers.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace SdlKit
{
	namespace
	{
		/** Room for what a display frame's lists usually come to before a buffer grows. */
		constexpr Uint32 InitialBytes = 64 * 1024;

		FGpuBuffer MakeBuffer(SDL_GPUDevice* Device, SDL_GPUBufferUsageFlags Usage, Uint32 Bytes)
		{
			SDL_GPUBufferCreateInfo Info{};
			Info.usage = Usage;
			Info.size = Bytes;
			return FGpuBuffer(Device, SDL_CreateGPUBuffer(Device, &Info));
		}

		FGpuTransferBuffer MakeTransfer(SDL_GPUDevice* Device, Uint32 Bytes)
		{
			SDL_GPUTransferBufferCreateInfo Info{};
			Info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
			Info.size = Bytes;
			return FGpuTransferBuffer(Device, SDL_CreateGPUTransferBuffer(Device, &Info));
		}

		bool SendThrough(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUTransferBuffer* Transfer, SDL_GPUBuffer* Buffer, std::span<const std::byte> Contents)
		{
			// Cycling gives each its own memory while an earlier frame may still read the last.
			void* Mapped = SDL_MapGPUTransferBuffer(Device, Transfer, true);
			if (Mapped == nullptr)
			{
				return false;
			}
			std::memcpy(Mapped, Contents.data(), Contents.size());
			SDL_UnmapGPUTransferBuffer(Device, Transfer);
			const SDL_GPUTransferBufferLocation Source{Transfer, 0};
			const SDL_GPUBufferRegion Destination{Buffer, 0, static_cast<Uint32>(Contents.size())};
			SDL_UploadToGPUBuffer(Copy, &Source, &Destination, true);
			return true;
		}
	}

	bool FStreamBuffer::Send(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, std::span<const std::byte> Contents)
	{
		const Uint32 Needed = static_cast<Uint32>(Contents.size());
		if (Needed > Capacity)
		{
			Capacity = std::bit_ceil(std::max(Needed, InitialBytes));
			Buffer = MakeBuffer(Device, Usage, Capacity);
			Transfer = MakeTransfer(Device, Capacity);
		}
		if (!Buffer || !Transfer || !SendThrough(Device, Copy, Transfer.Get(), Buffer.Get(), Contents))
		{
			Buffer.Reset();
			Capacity = 0;
			return false;
		}
		return true;
	}

	FGpuBuffer MakeFilledBuffer(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUBufferUsageFlags Usage, std::span<const std::byte> Contents)
	{
		const Uint32 Bytes = static_cast<Uint32>(Contents.size());
		FGpuBuffer Buffer = MakeBuffer(Device, Usage, Bytes);
		const FGpuTransferBuffer Transfer = MakeTransfer(Device, Bytes);
		return Buffer && Transfer && SendThrough(Device, Copy, Transfer.Get(), Buffer.Get(), Contents) ? std::move(Buffer) : FGpuBuffer();
	}
}
