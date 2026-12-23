#pragma once

#include "Display/DisplayDevice.h"
#include "Kit/Gpu/GpuResource.h"

#include <memory>

namespace SdlKit
{
	class FGpuCommon;
}

namespace Weltall::Sdl
{
	class FVramTexture;

	/** What the GPU itself draws into a VRAM's textures: the screen's pixels the core's VRAM lacks, and its texels upscaled. */
	class FVramRenderer
	{
	public:
		/** Null when its shaders or pipelines cannot be made (SDL_GetError says why). Common must outlive it. */
		static std::unique_ptr<FVramRenderer> Create(SDL_GPUDevice* Device, const SdlKit::FGpuCommon& Common);

		/** Puts a rectangle of the screen's pixels into Vram's units (FieldScreenUnits.hlsl), from Picture, 320 x 224; null: black. */
		void WriteScreen(SDL_GPUCommandBuffer* Commands, const FVramTexture& Vram, const FFieldScreenInVram& Region, SDL_GPUTexture* Picture) const;

		/** Brings Vram's upscaled texels up to date with its units, where it is to have them (TextureUpscale.hlsl). */
		void Upscale(SDL_GPUCommandBuffer* Commands, FVramTexture& Vram) const;

	private:
		FVramRenderer() = default;

		SDL_GPUDevice* Device = nullptr;
		const SdlKit::FGpuCommon* Common = nullptr;
		SdlKit::FGpuPipeline UnitsPipeline;
		SdlKit::FGpuPipeline DoublePipeline;
	};
}
