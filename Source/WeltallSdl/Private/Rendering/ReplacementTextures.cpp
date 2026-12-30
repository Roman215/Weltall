#include "Rendering/ReplacementTextures.h"

#include "Kit/Gpu/GpuCommon.h"
#include "Kit/Gpu/GpuTextures.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>

#include <algorithm>
#include <bit>
#include <span>

namespace Weltall::Sdl
{
	using namespace ReplacementTextures;

	namespace
	{
		/** A texture of Width texels a row filled from Data, its last row filled up with zeros. */
		template <typename TTexel>
		SdlKit::FGpuTexture MakeTable(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUTextureFormat Format, int32 Width, std::vector<TTexel>& Data)
		{
			const std::size_t Row = static_cast<std::size_t>(Width);
			const std::size_t Rows = std::max<std::size_t>(1, (Data.size() + Row - 1) / Row);
			Data.resize(Rows * Row);
			return SdlKit::MakeFilledTexture(Device, Copy, Format, Width, static_cast<int32>(Rows), std::as_bytes(std::span(Data)));
		}

		/** An atlas Changed.Rows tiles tall holding what Old held. */
		SdlKit::FGpuTexture GrowAtlas(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUTexture* Old, const FTextureReplacementUploads::FAtlas& Changed)
		{
			const int32 Width = Changed.Columns * TileSize;
			const SDL_GPUTextureFormat Format = Changed.bBlocks ? SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
			SdlKit::FGpuTexture Atlas = SdlKit::MakeTexture(Device, Format, Width, Changed.Rows * TileSize, SDL_GPU_TEXTUREUSAGE_SAMPLER);
			if (Atlas && Old != nullptr && Changed.OldRows > 0)
			{
				SDL_GPUTextureLocation From{};
				From.texture = Old;
				SDL_GPUTextureLocation Into{};
				Into.texture = Atlas.Get();
				SDL_CopyGPUTextureToTexture(Copy, &From, &Into, static_cast<Uint32>(Width), static_cast<Uint32>(Changed.OldRows * TileSize), 1, false);
			}
			return Atlas;
		}

		bool UploadPicture(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUTexture* Atlas, const FTextureModImage& Image, uint32 FirstTile, int32 Columns)
		{
			std::vector<FReplacementTileCopy> Copies = ReplacementTileCopies(Image, FirstTile, Columns);
			const std::size_t Size = (Image.Blocks.empty() ? Image.Rgba : Image.Blocks).size();
			const SdlKit::FGpuTransferBuffer Transfer = SdlKit::MakeFilledTransfer(Device, Size, [&Image, &Copies](std::span<std::byte> Into)
			{
				PackReplacementTiles(Image, Copies, Into);
			});
			if (!Transfer)
			{
				return false;
			}
			for (const FReplacementTileCopy& Tiles : Copies)
			{
				SdlKit::CopyToTexture(Copy, Transfer.Get(), Atlas, {Tiles.X, Tiles.Y, Tiles.Width, Tiles.Height, static_cast<uint32>(Tiles.Offset)});
			}
			return true;
		}
	}

	void FReplacementTextures::Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy)
	{
		for (FTextureReplacementUploads& Changed : std::exchange(Pending, {}))
		{
			if (bLost)
			{
				return;
			}
			bool bRoom = true;
			for (std::size_t Which = 0; Which < Atlases.size(); ++Which)
			{
				const FTextureReplacementUploads::FAtlas& Atlas = Changed.Atlases[Which];
				if (Atlas.bNew)
				{
					Atlases[Which] = GrowAtlas(Device, Copy, Atlases[Which].Get(), Atlas);
				}
				for (const auto& [Image, FirstTile] : Atlas.Pictures)
				{
					bRoom = bRoom && Atlases[Which] && UploadPicture(Device, Copy, Atlases[Which].Get(), *Image, FirstTile, Atlas.Columns);
				}
			}
			SurfaceShift = static_cast<uint32>(std::countr_zero(static_cast<uint32>(std::max(Changed.Atlases[1].Columns, 1))));
			if (Changed.bNewMaps)
			{
				RegionMaps = SdlKit::MakeTexture(Device, SDL_GPU_TEXTUREFORMAT_R16_UINT, MapsAcross * MapTexels, Changed.MapRows * MapTexels, SDL_GPU_TEXTUREUSAGE_SAMPLER);
			}
			for (const auto& [Slot, Map] : Changed.Maps)
			{
				const SdlKit::FGpuTransferBuffer Transfer = SdlKit::MakeFilledTransfer(Device, std::as_bytes(std::span(Map)));
				bRoom = bRoom && RegionMaps && Transfer;
				if (bRoom)
				{
					SdlKit::CopyToTexture(Copy, Transfer.Get(), RegionMaps.Get(),
						{Slot % MapsAcross * MapTexels, Slot / MapsAcross * MapTexels, MapTexels, MapTexels, 0});
				}
			}
			if (!Changed.Regions.empty())
			{
				Regions = MakeTable(Device, Copy, SDL_GPU_TEXTUREFORMAT_R32G32B32A32_UINT, RegionsWidth, Changed.Regions);
				Palettes = MakeTable(Device, Copy, SDL_GPU_TEXTUREFORMAT_R16_UINT, PaletteWidth, Changed.Palettes);
				bRoom = bRoom && Regions && Palettes;
			}
			if (Changed.bViews)
			{
				const int32 Slots = static_cast<int32>(Changed.Views.size());
				Views = MakeTable(Device, Copy, SDL_GPU_TEXTUREFORMAT_R32G32B32A32_UINT, std::min(Slots, LookupWidth), Changed.Views);
				ViewMask = static_cast<uint32>(Slots - 1);
				ViewCount = Changed.ViewCount;
				bRoom = bRoom && Views;
			}
			if (!bRoom)
			{
				bLost = true;
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The texture packs' pictures cannot be shown: %s", SDL_GetError());
			}
		}
	}

	std::array<SDL_GPUTextureSamplerBinding, FReplacementTextures::Count> FReplacementTextures::Bindings(const SdlKit::FGpuCommon& Common, SDL_GPUTexture* Units) const
	{
		const auto Read = [&Common](const SdlKit::FGpuTexture& Texture, SDL_GPUTexture* Otherwise) { return Common.ReadNearest(Texture ? Texture.Get() : Otherwise); };
		return {Read(Views, Units), Read(RegionMaps, Units), Read(Regions, Units), Read(Palettes, Units), Read(Atlases[0], Common.Clear()), Read(Atlases[1], Common.Clear())};
	}

	FReplacementParameters FReplacementTextures::Parameters() const
	{
		FReplacementParameters Made;
		Made.SurfaceShift = SurfaceShift;
		Made.Mask = ViewMask;
		Made.Count = bLost ? 0 : ViewCount;
		return Made;
	}
}
