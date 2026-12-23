#pragma once

#include <SDL3/SDL_gpu.h>

#include <utility>

namespace SdlKit
{
	/** A resource a GPU device made, released to that device when its owner lets it go. */
	template <typename TResource, void (*Release)(SDL_GPUDevice*, TResource*)>
	class TGpuResource
	{
	public:
		TGpuResource() = default;
		TGpuResource(SDL_GPUDevice* InDevice, TResource* InResource) : Device(InDevice), Resource(InResource) {}
		TGpuResource(TGpuResource&& Other) noexcept : Device(Other.Device), Resource(std::exchange(Other.Resource, nullptr)) {}
		TGpuResource& operator=(TGpuResource&& Other) noexcept
		{
			if (this != &Other)
			{
				Reset();
				Device = Other.Device;
				Resource = std::exchange(Other.Resource, nullptr);
			}
			return *this;
		}
		TGpuResource(const TGpuResource&) = delete;
		TGpuResource& operator=(const TGpuResource&) = delete;
		~TGpuResource() { Reset(); }

		void Reset()
		{
			if (Resource != nullptr)
			{
				Release(Device, Resource);
				Resource = nullptr;
			}
		}

		TResource* Get() const { return Resource; }
		explicit operator bool() const { return Resource != nullptr; }

	private:
		SDL_GPUDevice* Device = nullptr;
		TResource* Resource = nullptr;
	};

	using FGpuTexture = TGpuResource<SDL_GPUTexture, SDL_ReleaseGPUTexture>;
	using FGpuBuffer = TGpuResource<SDL_GPUBuffer, SDL_ReleaseGPUBuffer>;
	using FGpuTransferBuffer = TGpuResource<SDL_GPUTransferBuffer, SDL_ReleaseGPUTransferBuffer>;
	using FGpuSampler = TGpuResource<SDL_GPUSampler, SDL_ReleaseGPUSampler>;
	using FGpuShader = TGpuResource<SDL_GPUShader, SDL_ReleaseGPUShader>;
	using FGpuPipeline = TGpuResource<SDL_GPUGraphicsPipeline, SDL_ReleaseGPUGraphicsPipeline>;
}
