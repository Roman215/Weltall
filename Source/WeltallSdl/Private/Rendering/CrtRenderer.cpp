#include "Rendering/CrtRenderer.h"

#include "CrtGlowAcrossPS.h"
#include "CrtGlowDownPS.h"
#include "CrtLinesPS.h"
#include "CrtScreenPS.h"
#include "CrtSignalPS.h"
#include "Kit/Gpu/FullscreenPipeline.h"
#include "Kit/Gpu/GpuCommon.h"
#include "Kit/Gpu/RenderPass.h"
#include "Rendering/DisplayRects.h"

#include <iterator>

namespace Weltall::Sdl
{
	namespace
	{
		constexpr SDL_GPUTextureFormat LightFormat = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
	}

	std::unique_ptr<FCrtRenderer> FCrtRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, const SdlKit::FGpuCommon& Common)
	{
		std::unique_ptr<FCrtRenderer> Renderer(new FCrtRenderer());
		Renderer->Device = Device;
		Renderer->Common = &Common;
		SdlKit::FShaderBindings Bindings;
		Bindings.Samplers = 5;
		Bindings.UniformBuffers = 1;
		const struct
		{
			EPass Pass;
			SdlKit::FShaderCode Code;
			SDL_GPUTextureFormat Format;
		} Passes[] = {
			{EPass::Lines, {CrtLinesPSSpirv, CrtLinesPSMsl, "LinesPS"}, LightFormat},
			{EPass::Signal, {CrtSignalPSSpirv, CrtSignalPSMsl, "SignalPS"}, LightFormat},
			{EPass::GlowAcross, {CrtGlowAcrossPSSpirv, CrtGlowAcrossPSMsl, "GlowAcrossPS"}, LightFormat},
			{EPass::GlowDown, {CrtGlowDownPSSpirv, CrtGlowDownPSMsl, "GlowDownPS"}, LightFormat},
			{EPass::Screen, {CrtScreenPSSpirv, CrtScreenPSMsl, "ScreenPS"}, TargetFormat},
		};
		for (const auto& Pass : Passes)
		{
			SdlKit::FGpuPipeline& Pipeline = Renderer->Pipelines[static_cast<std::size_t>(Pass.Pass)];
			Pipeline = SdlKit::MakeFullscreenPipeline(Device, Pass.Code, Bindings, Pass.Format);
			if (!Pipeline)
			{
				return nullptr;
			}
		}
		return Renderer;
	}

	void FCrtRenderer::Bind(const SdlKit::FRenderPass& Pass, EPass Which, SDL_GPUTexture* Picture) const
	{
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), Pipelines[static_cast<std::size_t>(Which)].Get());
		// A pass is given what those before it drew alone: it cannot have its own target beside it.
		const auto Of = [this, Which](EPass Drawn) { return Drawn < Which && Made(Drawn) != nullptr ? Made(Drawn) : Common->Clear(); };
		const SDL_GPUTextureSamplerBinding Slots[] = {
			Common->ReadNearest(Picture != nullptr ? Picture : Common->Clear()),
			Common->ReadLinear(Of(EPass::Lines)),
			Common->ReadLinear(Of(EPass::Signal)),
			Common->ReadNearest(Of(EPass::GlowAcross)),
			Common->ReadLinear(Of(EPass::GlowDown)),
		};
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, Slots, static_cast<Uint32>(std::size(Slots)));
		SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &Parameters, sizeof(Parameters));
	}

	bool FCrtRenderer::Run(SDL_GPUCommandBuffer* Commands, EPass Which, SDL_GPUTexture* Picture, int32 Width, int32 Height)
	{
		SDL_GPUTexture* Target = Pictures[static_cast<std::size_t>(Which)].Fit(Device, LightFormat, Width, Height);
		if (Target == nullptr)
		{
			return false;
		}
		const SdlKit::FRenderPass Pass = SdlKit::FRenderPass::OnBlack(Commands, Target, Width, Height);
		Bind(Pass, Which, Picture);
		SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
		return true;
	}

	bool FCrtRenderer::Light(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Picture, const FPictureArea& Composed, const FDisplayRect& Shown, const FCrtParameters& Look,
		FScreenSize Screen)
	{
		const std::optional<FCrtRaster> Raster = CrtRaster(Composed, Shown.Width, Shown.Height, Look, Screen);
		if (!Raster)
		{
			return false;
		}
		Face = Shown;
		Parameters = {{Composed.Rect.Width, Composed.Rect.Height}, {Shown.Width, Shown.Height}, {static_cast<float>(Shown.X), static_cast<float>(Shown.Y)},
			{Look.CurveX, Look.CurveY}, {Composed.Rect.Width, Raster->LineCount}, {Raster->GlowWidth, Raster->LineCount}, Raster->SourceLinePitch, Raster->FirstSourceLineTop,
			Raster->LinePitch, Raster->FirstLineTop, Raster->LineCount, Look.MaskKind, Raster->MaskPitch, Look.MaskStrength, Look.LumaBlur * Raster->SourceLinePitch,
			Look.ChromaBlur * Raster->SourceLinePitch, Look.GlowRadius, Look.TubeGamma, Look.DisplayGamma, Look.ScanlineStrength, Look.GlowAmount,
			Look.CornerRadius * static_cast<float>(Shown.Height), Look.Vignette, {}};
		return Run(Commands, EPass::Lines, Picture, Composed.Rect.Width, Raster->LineCount) && Run(Commands, EPass::Signal, nullptr, Composed.Rect.Width, Raster->LineCount)
			&& (Look.GlowAmount <= 0.0f || (Run(Commands, EPass::GlowAcross, nullptr, Raster->GlowWidth, Raster->LineCount)
				&& Run(Commands, EPass::GlowDown, nullptr, Raster->GlowWidth, Raster->LineCount)));
	}

	void FCrtRenderer::Draw(const SdlKit::FRenderPass& Pass) const
	{
		if (Pass.SetArea(ToSdl(Face)))
		{
			Bind(Pass, EPass::Screen, nullptr);
			SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
		}
	}
}
