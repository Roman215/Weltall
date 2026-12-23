#include "Rendering/PicturePasses.h"

#include "BattlingTrailsMainPS.h"
#include "FillMainPS.h"
#include "Kit/Gpu/FullscreenPipeline.h"
#include "Kit/Gpu/GpuCommon.h"
#include "Kit/Gpu/RenderPass.h"
#include "PictureStretchMainPS.h"
#include "Rendering/DisplayRects.h"
#include "SceneResolveMainPS.h"
#include "ScreenBlurMainPS.h"

namespace Weltall::Sdl
{
	namespace
	{
		/** SceneResolve.hlsl's uniforms, padded to the 16 bytes uniform buffers are counted in, as the others. */
		struct FCopyParameters
		{
			int32 AreaOrigin[2] = {};
			int32 Factor = 1;
			int32 Padding = 0;
		};

		/** ScreenBlur.hlsl's uniforms. */
		struct FBlurParameters
		{
			float AreaUv[4] = {};
			float SourceSize[2] = {};
			float Step = 0.0f;
			float Padding = 0.0f;
		};

		SdlKit::FShaderBindings Bindings(uint32 Samplers, uint32 UniformBuffers)
		{
			SdlKit::FShaderBindings Made;
			Made.Samplers = Samplers;
			Made.UniformBuffers = UniformBuffers;
			return Made;
		}
	}

	std::unique_ptr<FPicturePasses> FPicturePasses::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, const SdlKit::FGpuCommon& Common)
	{
		std::unique_ptr<FPicturePasses> Passes(new FPicturePasses());
		Passes->Common = &Common;
		Passes->CopyPipeline = SdlKit::MakeFullscreenPipeline(Device, {SceneResolveMainPSSpirv, SceneResolveMainPSMsl, "MainPS"}, Bindings(1, 1), TargetFormat);
		Passes->StretchPipeline = SdlKit::MakeFullscreenPipeline(Device, {PictureStretchMainPSSpirv, PictureStretchMainPSMsl, "MainPS"}, Bindings(1, 1), TargetFormat);
		Passes->FillPipeline = SdlKit::MakeFullscreenPipeline(Device, {FillMainPSSpirv, FillMainPSMsl, "MainPS"}, Bindings(0, 1), TargetFormat);
		Passes->BlurPipeline = SdlKit::MakeFullscreenPipeline(Device, {ScreenBlurMainPSSpirv, ScreenBlurMainPSMsl, "MainPS"}, Bindings(1, 1), TargetFormat);
		Passes->DimPipeline = SdlKit::MakeFullscreenPipeline(Device, {BattlingTrailsMainPSSpirv, BattlingTrailsMainPSMsl, "MainPS"}, Bindings(1, 0), TargetFormat);
		return Passes->CopyPipeline && Passes->StretchPipeline && Passes->FillPipeline && Passes->BlurPipeline && Passes->DimPipeline ? std::move(Passes) : nullptr;
	}

	void FPicturePasses::Copy(const SdlKit::FRenderPass& Pass, SDL_GPUTexture* Source, const FDisplayRect& Area, int32 OriginX, int32 OriginY, int32 Factor) const
	{
		if (Source == nullptr || !Pass.SetArea(ToSdl(Area)))
		{
			return;
		}
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), CopyPipeline.Get());
		const SDL_GPUTextureSamplerBinding Texture = Common->ReadNearest(Source);
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, &Texture, 1);
		const FCopyParameters Parameters{{OriginX, OriginY}, Factor};
		SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &Parameters, sizeof(Parameters));
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
	}

	void FPicturePasses::Stretch(const SdlKit::FRenderPass& Pass, SDL_GPUTexture* Source, const FDisplayRect& Area) const
	{
		if (Source == nullptr || !Pass.SetArea(ToSdl(Area)))
		{
			return;
		}
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), StretchPipeline.Get());
		const SDL_GPUTextureSamplerBinding Texture = Common->ReadNearest(Source);
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, &Texture, 1);
		const float Parameters[4] = {static_cast<float>(Area.X), static_cast<float>(Area.Y), static_cast<float>(Area.Width), static_cast<float>(Area.Height)};
		SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, Parameters, sizeof(Parameters));
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
	}

	void FPicturePasses::Fill(const SdlKit::FRenderPass& Pass, const FDisplayRect& Area, const FFloat3& Color) const
	{
		if (!Pass.SetArea(ToSdl(Area)))
		{
			return;
		}
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), FillPipeline.Get());
		const float Parameters[4] = {Color.X, Color.Y, Color.Z, 1.0f};
		SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, Parameters, sizeof(Parameters));
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
	}

	void FPicturePasses::Blur(const SdlKit::FRenderPass& Pass, SDL_GPUTexture* Source, const FDisplayRect& Area, float Step) const
	{
		if (Source == nullptr || !Pass.SetArea(ToSdl(Area)))
		{
			return;
		}
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), BlurPipeline.Get());
		const SDL_GPUTextureSamplerBinding Texture = Common->ReadLinear(Source);
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, &Texture, 1);
		const float Width = static_cast<float>(Pass.Width());
		const float Height = static_cast<float>(Pass.Height());
		const FBlurParameters Parameters{{(static_cast<float>(Area.X) + 0.5f) / Width, (static_cast<float>(Area.Y) + 0.5f) / Height,
			(static_cast<float>(Area.X + Area.Width) - 0.5f) / Width, (static_cast<float>(Area.Y + Area.Height) - 0.5f) / Height}, {Width, Height}, Step};
		SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &Parameters, sizeof(Parameters));
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
	}

	void FPicturePasses::Dim(const SdlKit::FRenderPass& Pass, SDL_GPUTexture* Source, const FDisplayRect& Area) const
	{
		if (Source == nullptr || !Pass.SetArea(ToSdl(Area)))
		{
			return;
		}
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), DimPipeline.Get());
		const SDL_GPUTextureSamplerBinding Texture = Common->ReadNearest(Source);
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, &Texture, 1);
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
	}
}
