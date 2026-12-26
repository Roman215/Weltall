#include "TextureReplacementGpu.h"

#include "RHICommandList.h"
#include "RHITextureInitializer.h"
#include "RenderingThread.h"

namespace
{
	using namespace Weltall::ReplacementTextures;

	const TCHAR* const AtlasNames[2] = {TEXT("TextureReplacementAtlas"), TEXT("TextureReplacementSurfaces")};

	FTextureRHIRef CreateEmpty(FRHICommandListBase& RHICmdList, const TCHAR* Name, FIntPoint Size, EPixelFormat Format)
	{
		return RHICmdList.CreateTexture(FRHITextureCreateDesc::Create2D(Name, Size, Format)
			.SetFlags(ETextureCreateFlags::ShaderResource).SetInitialState(ERHIAccess::SRVMask));
	}

	/** A texture of Width texels a row filled from Data, its last row padded with zeros. */
	FTextureRHIRef CreateFilled(FRHICommandListBase& RHICmdList, const TCHAR* Name, int32 Width, EPixelFormat Format, const void* Data, int32 Count,
		int32 BytesPerTexel)
	{
		const int32 Rows = FMath::Max(1, FMath::DivideAndRoundUp(Count, Width));
		const auto Desc = FRHITextureCreateDesc::Create2D(Name, FIntPoint(Width, Rows), Format)
			.SetFlags(ETextureCreateFlags::ShaderResource).SetInitialState(ERHIAccess::SRVMask).SetInitActionInitializer();
		FRHITextureInitializer Initializer = RHICmdList.CreateTextureInitializer(Desc);
		const auto Target = Initializer.GetTexture2DSubresource(0);
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			uint8* Into = static_cast<uint8*>(Target.Data) + static_cast<uint64>(Row) * Target.Stride;
			const int32 Filled = FMath::Clamp(Count - Row * Width, 0, Width);
			FMemory::Memzero(Into, static_cast<SIZE_T>(Width) * BytesPerTexel);
			if (Filled > 0) FMemory::Memcpy(Into, static_cast<const uint8*>(Data) + static_cast<uint64>(Row) * Width * BytesPerTexel, static_cast<SIZE_T>(Filled) * BytesPerTexel);
		}
		return Initializer.Finalize();
	}

	template <typename T>
	FTextureRHIRef CreateFilled(FRHICommandListBase& RHICmdList, const TCHAR* Name, int32 Width, EPixelFormat Format, const std::vector<T>& Data)
	{
		return CreateFilled(RHICmdList, Name, Width, Format, Data.data(), static_cast<int32>(Data.size()), sizeof(T));
	}

	void UploadPicture(FRHICommandListImmediate& RHICmdList, FRHITexture* Atlas, const Weltall::FTextureModImage& Image, uint32 FirstTile, int32 Columns)
	{
		const uint8* const Data = Image.Blocks.empty() ? Image.Rgba.data() : Image.Blocks.data();
		const uint32 Pitch = static_cast<uint32>(Weltall::ReplacementRowBytes(Image));
		for (const Weltall::FReplacementTileCopy& Copy : Weltall::ReplacementTileCopies(Image, FirstTile, Columns))
		{
			const FUpdateTextureRegion2D Region(Copy.X, Copy.Y, 0, 0, Copy.Width, Copy.Height);
			RHICmdList.UpdateTexture2D(Atlas, 0, Region, Pitch, Data + Copy.Offset);
		}
	}

	/**
	 * Writes parts of a texture the shaders read. An update by itself leaves the driver free to drop the rest of the texture
	 * (Vulkan: a layout that starts undefined), so the texture is made ready for all of them here.
	 */
	template <typename TWrite>
	void WriteParts(FRHICommandListImmediate& RHICmdList, FRHITexture* Texture, TWrite&& Write)
	{
		RHICmdList.Transition(FRHITransitionInfo(Texture, ERHIAccess::SRVMask, ERHIAccess::CopyDest));
		{
			const FRHICommandListScopedAllowExtraTransitions Unprepared(RHICmdList, false);
			Write();
		}
		RHICmdList.Transition(FRHITransitionInfo(Texture, ERHIAccess::CopyDest, ERHIAccess::SRVMask));
	}

	/** An atlas Changed.Rows tiles tall holding what Old held. */
	FTextureRHIRef GrowAtlas(FRHICommandListImmediate& RHICmdList, const TCHAR* Name, FRHITexture* Old, const Weltall::FTextureReplacementUploads::FAtlas& Changed)
	{
		const int32 Width = Changed.Columns * TileSize;
		FTextureRHIRef Atlas = CreateEmpty(RHICmdList, Name, FIntPoint(Width, Changed.Rows * TileSize), Changed.bBlocks ? PF_BC7 : PF_R8G8B8A8);
		if (Changed.OldRows == 0) return Atlas;
		RHICmdList.Transition({FRHITransitionInfo(Old, ERHIAccess::SRVMask, ERHIAccess::CopySrc), FRHITransitionInfo(Atlas, ERHIAccess::SRVMask, ERHIAccess::CopyDest)});
		FRHICopyTextureInfo Copy;
		Copy.Size = FIntVector(Width, Changed.OldRows * TileSize, 1);
		RHICmdList.CopyTexture(Old, Atlas, Copy);
		RHICmdList.Transition({FRHITransitionInfo(Old, ERHIAccess::CopySrc, ERHIAccess::SRVMask), FRHITransitionInfo(Atlas, ERHIAccess::CopyDest, ERHIAccess::SRVMask)});
		return Atlas;
	}
}

void FTextureReplacementGpu::InitRHI(FRHICommandListBase& RHICmdList)
{
	const uint32 Zero = 0;
	const FUintVector4 Missing(EmptyView, 0, 0, 0);
	Gpu.Views = CreateFilled(RHICmdList, TEXT("TextureReplacementViews"), 1, PF_R32G32B32A32_UINT, &Missing, 1, sizeof(FUintVector4));
	Gpu.RegionMaps = CreateFilled(RHICmdList, TEXT("TextureReplacementMaps"), 1, PF_R16_UINT, &Zero, 1, sizeof(uint16));
	Gpu.Regions = CreateFilled(RHICmdList, TEXT("TextureReplacementRegions"), 1, PF_R32G32B32A32_UINT, &Missing, 1, sizeof(FUintVector4));
	Gpu.Palettes = CreateFilled(RHICmdList, TEXT("TextureReplacementPalettes"), 1, PF_R16_UINT, &Zero, 1, sizeof(uint16));
	// The shaders read neither before a picture is in it.
	for (int32 Which = 0; Which < 2; ++Which) Gpu.Atlases[Which] = CreateFilled(RHICmdList, AtlasNames[Which], 1, PF_R8G8B8A8, &Zero, 1, sizeof(uint32));
	Gpu.ViewMask = 0;
	Gpu.ViewCount = 0;
}

void FTextureReplacementGpu::ReleaseRHI()
{
	Gpu = FTextureReplacementResources{};
}

void FTextureReplacementGpu::Send(Weltall::FTextureReplacementUploads&& Changed)
{
	ENQUEUE_RENDER_COMMAND(UploadTextureReplacements)([this, Uploads = MoveTemp(Changed)](FRHICommandListImmediate& RHICmdList)
	{
		for (int32 Which = 0; Which < 2; ++Which)
		{
			const Weltall::FTextureReplacementUploads::FAtlas& New = Uploads.Atlases[Which];
			if (New.bNew) Gpu.Atlases[Which] = GrowAtlas(RHICmdList, AtlasNames[Which], Gpu.Atlases[Which], New);
			if (New.Pictures.empty()) continue;
			WriteParts(RHICmdList, Gpu.Atlases[Which], [&]
			{
				for (const auto& [Image, FirstTile] : New.Pictures) UploadPicture(RHICmdList, Gpu.Atlases[Which], *Image, FirstTile, New.Columns);
			});
		}
		Gpu.SurfaceShift = FMath::FloorLog2(static_cast<uint32>(FMath::Max(1, Uploads.Atlases[1].Columns)));
		if (Uploads.bNewMaps)
		{
			Gpu.RegionMaps = CreateEmpty(RHICmdList, TEXT("TextureReplacementMaps"), FIntPoint(MapsAcross * MapTexels, Uploads.MapRows * MapTexels), PF_R16_UINT);
		}
		if (!Uploads.Maps.empty())
		{
			WriteParts(RHICmdList, Gpu.RegionMaps, [&]
			{
				for (const auto& [Slot, Map] : Uploads.Maps)
				{
					const FUpdateTextureRegion2D Region(Slot % MapsAcross * MapTexels, Slot / MapsAcross * MapTexels, 0, 0, MapTexels, MapTexels);
					RHICmdList.UpdateTexture2D(Gpu.RegionMaps, 0, Region, MapTexels * sizeof(uint16), reinterpret_cast<const uint8*>(Map.data()));
				}
			});
		}
		if (!Uploads.Regions.empty())
		{
			Gpu.Regions = CreateFilled(RHICmdList, TEXT("TextureReplacementRegions"), RegionsWidth, PF_R32G32B32A32_UINT, Uploads.Regions);
			Gpu.Palettes = CreateFilled(RHICmdList, TEXT("TextureReplacementPalettes"), PaletteWidth, PF_R16_UINT, Uploads.Palettes);
		}
		if (Uploads.bViews)
		{
			const int32 Count = static_cast<int32>(Uploads.Views.size());
			Gpu.Views = CreateFilled(RHICmdList, TEXT("TextureReplacementViews"), FMath::Min(Count, LookupWidth), PF_R32G32B32A32_UINT, Uploads.Views);
			Gpu.ViewMask = static_cast<uint32>(Count - 1);
			Gpu.ViewCount = Uploads.ViewCount;
		}
	});
}
