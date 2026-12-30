#include "Kit/Gpu/GpuTextures.h"

#include <cstring>

namespace SdlKit
{
	FGpuTexture MakeTexture(SDL_GPUDevice* Device, SDL_GPUTextureFormat Format, int Width, int Height, SDL_GPUTextureUsageFlags Usage,
		SDL_GPUSampleCount Samples)
	{
		SDL_GPUTextureCreateInfo Info{};
		Info.type = SDL_GPU_TEXTURETYPE_2D;
		Info.format = Format;
		Info.usage = Usage;
		Info.width = static_cast<Uint32>(Width);
		Info.height = static_cast<Uint32>(Height);
		Info.layer_count_or_depth = 1;
		Info.num_levels = 1;
		Info.sample_count = Samples;
		return FGpuTexture(Device, SDL_CreateGPUTexture(Device, &Info));
	}

	void CopyToTexture(SDL_GPUCopyPass* Copy, SDL_GPUTransferBuffer* Source, SDL_GPUTexture* Texture, int Width, int Height)
	{
		CopyToTexture(Copy, Source, Texture, {0, 0, Width, Height, 0});
	}

	void CopyToTexture(SDL_GPUCopyPass* Copy, SDL_GPUTransferBuffer* Source, SDL_GPUTexture* Texture, const FTexturePart& Part)
	{
		SDL_GPUTextureTransferInfo From{};
		From.transfer_buffer = Source;
		From.offset = Part.Offset;
		From.pixels_per_row = static_cast<Uint32>(Part.Width);
		From.rows_per_layer = static_cast<Uint32>(Part.Height);
		SDL_GPUTextureRegion Region{};
		Region.texture = Texture;
		Region.x = static_cast<Uint32>(Part.X);
		Region.y = static_cast<Uint32>(Part.Y);
		Region.w = static_cast<Uint32>(Part.Width);
		Region.h = static_cast<Uint32>(Part.Height);
		Region.d = 1;
		SDL_UploadToGPUTexture(Copy, &From, &Region, false);
	}

	FGpuTransferBuffer MakeFilledTransfer(SDL_GPUDevice* Device, std::span<const std::byte> Bytes)
	{
		return MakeFilledTransfer(Device, Bytes.size(), [Bytes](std::span<std::byte> Into) { std::memcpy(Into.data(), Bytes.data(), Bytes.size()); });
	}

	FGpuTransferBuffer MakeFilledTransfer(SDL_GPUDevice* Device, std::size_t Size, const std::function<void(std::span<std::byte>)>& Fill)
	{
		SDL_GPUTransferBufferCreateInfo Info{};
		Info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
		Info.size = static_cast<Uint32>(Size);
		FGpuTransferBuffer Transfer(Device, SDL_CreateGPUTransferBuffer(Device, &Info));
		void* Mapped = Transfer ? SDL_MapGPUTransferBuffer(Device, Transfer.Get(), false) : nullptr;
		if (Mapped == nullptr)
		{
			return {};
		}
		Fill({static_cast<std::byte*>(Mapped), Size});
		SDL_UnmapGPUTransferBuffer(Device, Transfer.Get());
		return Transfer;
	}

	FGpuTexture MakeFilledTexture(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUTextureFormat Format, int Width, int Height,
		std::span<const std::byte> Texels)
	{
		FGpuTexture Texture = MakeTexture(Device, Format, Width, Height, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		const FGpuTransferBuffer Transfer = Texture ? MakeFilledTransfer(Device, Texels) : FGpuTransferBuffer();
		if (!Transfer)
		{
			return {};
		}
		CopyToTexture(Copy, Transfer.Get(), Texture.Get(), Width, Height);
		return Texture;
	}
}
