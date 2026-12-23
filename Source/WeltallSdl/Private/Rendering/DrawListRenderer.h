#pragma once

#include "Kit/Gpu/GpuBuffers.h"
#include "Kit/Gpu/GpuResource.h"
#include "Presentation/DrawListBatch.h"

#include <array>
#include <memory>
#include <vector>

namespace SdlKit
{
	class FGpuCommon;
	class FRenderPass;
}

namespace Weltall::Sdl
{
	class FVramTexture;

	/**
	 * Draws screens' 2D layers with the GPU's rules (BuildDrawListBatch's triangles and runs, ScreenDrawList.hlsl), into
	 * targets of one format. A display frame's lists are prepared, their triangles sent together, then drawn.
	 */
	class FDrawListRenderer
	{
	public:
		/** A list prepared for the display frame: where its triangles lie among the frame's, its runs, and where it draws. */
		struct FPrepared
		{
			uint32 FirstVertex = 0;
			std::vector<FDrawListRun> Runs;
			FDrawListTarget Target;
			const FVramTexture* Vram = nullptr;
		};

		/** Null when its shaders or pipelines cannot be made (SDL_GetError says why). Common must outlive it. */
		static std::unique_ptr<FDrawListRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, const SdlKit::FGpuCommon& Common);

		/** A new display frame: the lists prepared for the last are let go. */
		void BeginFrame();

		/** Frame's triangles added to the display frame's, its textures fetched from Vram. */
		FPrepared Prepare(const FDrawListFrame& Frame, const FDrawListTarget& Target, const FVramTexture& Vram);

		/** Sends the display frame's triangles. Copy pass, after every Prepare of the frame. */
		void Upload(SDL_GPUCopyPass* Copy);

		/** Draws a prepared list into a target of Create's format and of the prepared target's size. */
		void Draw(const SdlKit::FRenderPass& Pass, const FPrepared& Prepared) const;

	private:
		FDrawListRenderer() = default;

		SDL_GPUDevice* Device = nullptr;
		const SdlKit::FGpuCommon* Common = nullptr;
		/** One a blend state (EDrawListBlend). */
		std::array<SdlKit::FGpuPipeline, 4> Pipelines;
		SdlKit::FStreamBuffer Vertices{SDL_GPU_BUFFERUSAGE_VERTEX};
		std::vector<FDrawListVertex> FrameVertices;
		FDrawListBatch Batch;
	};
}
