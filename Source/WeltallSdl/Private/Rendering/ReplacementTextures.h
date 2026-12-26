#pragma once

#include "Kit/Gpu/GpuResource.h"
#include "Textures/TextureReplacementTables.h"

#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace SdlKit
{
	class FGpuCommon;
}

namespace Weltall::Sdl
{

	/** The uniforms TextureReplacements.ush reads; none are found with a Count of 0. */
	struct FReplacementParameters
	{
		uint32 SurfaceShift = 0;
		uint32 Mask = 0;
		uint32 Count = 0;
	};

	/** The textures the shaders find a VRAM's replacement pictures in (FTextureReplacementTables). */
	class FReplacementTextures
	{
	public:
		/** How many of them a pixel shader binds, after its own (TextureReplacementTextures.hlsli). */
		static constexpr std::size_t Count = 6;
		/** The first of them, which say what stands for which texels: the vertex shader of the 3D scenes binds them too. */
		static constexpr std::size_t Tables = 3;

		/** What has changed in them, to be sent with the next Upload. */
		void Take(FTextureReplacementUploads Changed) { Pending.push_back(std::move(Changed)); }
		bool HasUpload() const { return !Pending.empty(); }
		void Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy);

		/** In the shaders' order. Before a texture has anything, Units stands for one of integers and a clear pixel for one of colours. */
		std::array<SDL_GPUTextureSamplerBinding, Count> Bindings(const SdlKit::FGpuCommon& Common, SDL_GPUTexture* Units) const;
		FReplacementParameters Parameters() const;

	private:
		std::vector<FTextureReplacementUploads> Pending;
		SdlKit::FGpuTexture Views;
		SdlKit::FGpuTexture RegionMaps;
		SdlKit::FGpuTexture Regions;
		SdlKit::FGpuTexture Palettes;
		/** That of the pictures that stand for texels, and that of surfaces', whose tiles across are this power of two. */
		std::array<SdlKit::FGpuTexture, 2> Atlases;
		uint32 SurfaceShift = 0;
		uint32 ViewMask = 0;
		uint32 ViewCount = 0;
		/** The GPU had no room for one of them: no replacement shows any more. */
		bool bLost = false;
	};
}
