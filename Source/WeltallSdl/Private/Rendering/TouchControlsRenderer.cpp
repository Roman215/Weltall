#include "Rendering/TouchControlsRenderer.h"

#include "Rendering/BlendState.h"
#include "Kit/Gpu/FullscreenPipeline.h"
#include "Kit/Gpu/RenderPass.h"
#include "Rendering/DisplayRects.h"
#include "TouchControlsMainPS.h"

namespace Weltall::Sdl
{
	namespace
	{
		/** TouchControls.hlsl's uniforms, padded to the 16 bytes uniform buffers are counted in. */
		struct FParameters
		{
			float Centre[2] = {};
			float Radius = 0.0f;
			uint32 Kind = 0;
			float Knob[2] = {};
			uint32 Held = 0;
			float KnobRadius = 0.0f;
			float Opacity = 1.0f;
			float Padding[3] = {};
		};
		static_assert(sizeof(FParameters) == 48);
	}

	std::unique_ptr<FTouchControlsRenderer> FTouchControlsRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat)
	{
		SdlKit::FShaderBindings Bindings;
		Bindings.UniformBuffers = 1;
		std::unique_ptr<FTouchControlsRenderer> Renderer(new FTouchControlsRenderer());
		Renderer->Pipeline = SdlKit::MakeFullscreenPipeline(Device, {TouchControlsMainPSSpirv, TouchControlsMainPSMsl, "MainPS"}, Bindings, TargetFormat,
			BlendState(EBlendState::Premultiplied));
		return Renderer->Pipeline ? std::move(Renderer) : nullptr;
	}

	void FTouchControlsRenderer::Draw(const SdlKit::FRenderPass& Pass, const FTouchControlsDraw& Controls) const
	{
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), Pipeline.Get());
		for (const FTouchControlsDraw::FControl& Control : Controls.Controls)
		{
			if (!Pass.SetArea(ToSdl(TouchControlArea(Control))))
			{
				continue;
			}
			const FParameters Parameters{{Control.X, Control.Y}, Control.Radius, Control.Kind, {Control.KnobX, Control.KnobY}, Control.Held,
				FTouchControlsDraw::KnobRadius, Controls.Opacity};
			SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &Parameters, sizeof(Parameters));
			SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
		}
	}
}
