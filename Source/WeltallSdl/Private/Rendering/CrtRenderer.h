#pragma once

#include "Kit/Gpu/KeptTexture.h"
#include "Presentation/CrtRaster.h"

#include <array>
#include <cstddef>
#include <memory>

namespace SdlKit
{
	class FGpuCommon;
	class FRenderPass;
}

namespace Weltall::Sdl
{

	/** Shows a composed picture as a CRT does (Crt.hlsl), into targets of one format. */
	class FCrtRenderer
	{
	public:
		/** Null when its shaders or pipelines cannot be made (SDL_GetError says why). Common must outlive it. */
		static std::unique_ptr<FCrtRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, const SdlKit::FGpuCommon& Common);

		/**
		 * Draws the light of the tube that shows Picture, a frame of Screen composed in Composed, over Shown of a target.
		 * Outside any pass; false when there is none to show.
		 */
		bool Light(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Picture, const FPictureArea& Composed, const FDisplayRect& Shown, const FCrtParameters& Look,
			FScreenSize Screen);

		/** Draws the tube's face over Light's Shown. */
		void Draw(const SdlKit::FRenderPass& Pass) const;

	private:
		enum class EPass : uint8
		{
			Lines,
			Signal,
			GlowAcross,
			GlowDown,
			Screen,
			Count,
		};

		/** Crt.hlsl's uniforms; each pass reads its share. */
		struct FParameters
		{
			int32 SourceSize[2] = {};
			int32 OutputSize[2] = {};
			float AreaMin[2] = {};
			float Curve[2] = {};
			int32 LinesSize[2] = {};
			int32 GlowSize[2] = {};
			float SourceLinePitch = 0.0f;
			float FirstSourceLineTop = 0.0f;
			float LinePitch = 0.0f;
			float FirstLineTop = 0.0f;
			int32 LineCount = 0;
			int32 MaskKind = 0;
			int32 MaskPitch = 0;
			float MaskStrength = 0.0f;
			float LumaSigma = 0.0f;
			float ChromaSigma = 0.0f;
			float GlowSigma = 0.0f;
			float TubeGamma = 0.0f;
			float DisplayGamma = 0.0f;
			float ScanlineStrength = 0.0f;
			float GlowAmount = 0.0f;
			float CornerRadius = 0.0f;
			float Vignette = 0.0f;
			float Padding[3] = {};
		};
		static_assert(sizeof(FParameters) == 128);

		FCrtRenderer() = default;

		void Bind(const SdlKit::FRenderPass& Pass, EPass Which, SDL_GPUTexture* Picture) const;
		/** Runs a pass into its picture, Width x Height; false when the GPU has no room for it. */
		bool Run(SDL_GPUCommandBuffer* Commands, EPass Which, SDL_GPUTexture* Picture, int32 Width, int32 Height);
		SDL_GPUTexture* Made(EPass Which) const { return Pictures[static_cast<std::size_t>(Which)].Texture.Get(); }

		SDL_GPUDevice* Device = nullptr;
		const SdlKit::FGpuCommon* Common = nullptr;
		std::array<SdlKit::FGpuPipeline, static_cast<std::size_t>(EPass::Count)> Pipelines;
		/** What each pass but the last drew. */
		std::array<SdlKit::FKeptTexture, static_cast<std::size_t>(EPass::Screen)> Pictures;
		FParameters Parameters;
		FDisplayRect Face;
	};
}
