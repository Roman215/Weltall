#pragma once

#include "Kit/Gpu/GpuBuffers.h"
#include "Kit/Gpu/GpuResource.h"
#include "Scene/FieldPictureDraw.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace SdlKit
{
	class FGpuCommon;
	class FRenderPass;
}

namespace Weltall::Sdl
{

	/**
	 * Draws pictures already drawn again over triangles (FFieldPictureDraw, FieldPicture.hlsl), into targets of one format.
	 * A display frame's are prepared, their triangles sent together, then drawn.
	 */
	class FPictureRenderer
	{
	public:
		/** A picture's triangles prepared for the display frame: where they lie among the frame's, and how they are drawn. */
		struct FPrepared
		{
			SDL_GPUTexture* Source = nullptr;
			uint32 FirstVertex = 0;
			uint32 VertexCount = 0;
			FFloat4 Placement;
			FFloat4 SourcePlacement;
			float ColorScale = 1.0f;
			EFieldPictureBlend Blend = EFieldPictureBlend::Opaque;
			/** The pixels drawn in; without, the whole target. */
			std::optional<FDisplayRect> Area;
		};

		/** Null when its shaders or pipelines cannot be made (SDL_GetError says why). Common must outlive it. */
		static std::unique_ptr<FPictureRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, SDL_GPUSampleCount MultisampledCount,
			const SdlKit::FGpuCommon& Common);

		/** A new display frame: what was prepared for the last is let go. */
		void BeginFrame() { FrameVertices.clear(); }

		/** Picture's triangles added to the display frame's, showing Source. */
		FPrepared Prepare(SDL_GPUTexture* Source, const FFieldPictureDraw& Picture);

		/** Sends the display frame's triangles. Copy pass, after every Prepare of the frame. */
		void Upload(SDL_GPUCopyPass* Copy);

		/** Draws a prepared picture; bMultisampled: the pass's target has Create's MultisampledCount. */
		void Draw(const SdlKit::FRenderPass& Pass, const FPrepared& Prepared, bool bMultisampled = false) const;

	private:
		/** A corner as FieldPicture.hlsl reads it. */
		struct FVertex
		{
			FFloat4 Places;
			float Shade = 1.0f;
		};

		FPictureRenderer() = default;

		SDL_GPUDevice* Device = nullptr;
		const SdlKit::FGpuCommon* Common = nullptr;
		/** One for each way of blending, over a target of one sample a pixel, then of more. */
		std::array<std::array<SdlKit::FGpuPipeline, 3>, 2> Pipelines;
		std::vector<FVertex> FrameVertices;
		SdlKit::FStreamBuffer Vertices{SDL_GPU_BUFFERUSAGE_VERTEX};
	};
}
