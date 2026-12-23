#pragma once

#include "Kit/Gpu/GpuResource.h"
#include "Presentation/TouchControls.h"

#include <memory>

namespace SdlKit
{
	class FRenderPass;
}

namespace Weltall::Sdl
{

	/** Draws the touch pad's controls over what a target of one format shows, each in its own square (TouchControls.hlsl). */
	class FTouchControlsRenderer
	{
	public:
		/** Null when its shader or pipeline cannot be made (SDL_GetError says why). */
		static std::unique_ptr<FTouchControlsRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat);

		void Draw(const SdlKit::FRenderPass& Pass, const FTouchControlsDraw& Controls) const;

	private:
		FTouchControlsRenderer() = default;

		SdlKit::FGpuPipeline Pipeline;
	};
}
