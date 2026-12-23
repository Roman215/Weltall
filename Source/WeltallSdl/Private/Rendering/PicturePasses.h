#pragma once

#include "Kit/Gpu/GpuResource.h"
#include "Graphics/FloatVectors.h"
#include "Presentation/ScreenLayout.h"

#include <memory>

namespace SdlKit
{
	class FGpuCommon;
	class FRenderPass;
}

namespace Weltall::Sdl
{

	/** What is drawn over a rectangle of a target of one format, pixel by pixel: pictures already drawn, and colours. */
	class FPicturePasses
	{
	public:
		/** Null when its shaders or pipelines cannot be made (SDL_GetError says why). Common must outlive it. */
		static std::unique_ptr<FPicturePasses> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, const SdlKit::FGpuCommon& Common);

		/** Source, whose first pixel lies at (OriginX, OriginY) of the target, each pixel the mean of Factor x Factor of its own. */
		void Copy(const SdlKit::FRenderPass& Pass, SDL_GPUTexture* Source, const FDisplayRect& Area, int32 OriginX, int32 OriginY, int32 Factor = 1) const;

		/** The whole of Source stretched over Area, each pixel the nearest of its own (PictureStretch.hlsl). */
		void Stretch(const SdlKit::FRenderPass& Pass, SDL_GPUTexture* Source, const FDisplayRect& Area) const;

		void Fill(const SdlKit::FRenderPass& Pass, const FDisplayRect& Area, const FFloat3& Color) const;

		/** Source, a picture of the target's size, blurred within Area as the console's 2 x 2 means of pixels Step across do (ScreenBlur.hlsl). */
		void Blur(const SdlKit::FRenderPass& Pass, SDL_GPUTexture* Source, const FDisplayRect& Area, float Step) const;

		/** Source, a picture of the target's size, dimmed over what is there, as the arena's demonstration copies its frame before (BattlingTrails.hlsl). */
		void Dim(const SdlKit::FRenderPass& Pass, SDL_GPUTexture* Source, const FDisplayRect& Area) const;

	private:
		FPicturePasses() = default;

		const SdlKit::FGpuCommon* Common = nullptr;
		SdlKit::FGpuPipeline CopyPipeline;
		SdlKit::FGpuPipeline StretchPipeline;
		SdlKit::FGpuPipeline FillPipeline;
		SdlKit::FGpuPipeline BlurPipeline;
		SdlKit::FGpuPipeline DimPipeline;
	};
}
