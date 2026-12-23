#pragma once

#include "Kit/Gpu/GpuResource.h"

#include <cstddef>
#include <span>
#include <vector>

namespace SdlKit
{
	/** A buffer on the GPU filled anew each time it is used, grown as its contents need, and what they are sent through. */
	class FStreamBuffer
	{
	public:
		explicit FStreamBuffer(SDL_GPUBufferUsageFlags InUsage) : Usage(InUsage) {}

		/** Sends Contents; what earlier commands draw from it is theirs still. False, and the buffer empty, where the GPU has no room. */
		bool Send(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, std::span<const std::byte> Contents);

		/** Sends a list; an empty one as one element of zeroes, for a shader that reads the buffer whatever the list holds. */
		template <typename TElement>
		bool SendList(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, const std::vector<TElement>& List)
		{
			static const TElement Nothing{};
			return Send(Device, Copy, std::as_bytes(List.empty() ? std::span(&Nothing, 1) : std::span(List)));
		}

		/** Null before the first contents, or where the GPU has no room. */
		SDL_GPUBuffer* Get() const { return Buffer.Get(); }

	private:
		SDL_GPUBufferUsageFlags Usage;
		FGpuBuffer Buffer;
		FGpuTransferBuffer Transfer;
		Uint32 Capacity = 0;
	};

	/** A buffer that holds Contents once Copy has run; empty when it cannot be made. */
	FGpuBuffer MakeFilledBuffer(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUBufferUsageFlags Usage, std::span<const std::byte> Contents);
}
