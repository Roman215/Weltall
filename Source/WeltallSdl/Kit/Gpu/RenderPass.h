#pragma once

#include <SDL3/SDL_gpu.h>

namespace SdlKit
{
	/** A render pass over a target of a size, which ends when it goes out of scope. */
	class FRenderPass
	{
	public:
		FRenderPass(SDL_GPUCommandBuffer* InCommands, const SDL_GPUColorTargetInfo& Color, int InWidth, int InHeight,
			const SDL_GPUDepthStencilTargetInfo* Depth = nullptr);
		/** Over what Texture holds. */
		static FRenderPass Over(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Texture, int Width, int Height);
		/** On black. */
		static FRenderPass OnBlack(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Texture, int Width, int Height);
		~FRenderPass();
		FRenderPass(const FRenderPass&) = delete;
		FRenderPass& operator=(const FRenderPass&) = delete;

		SDL_GPUCommandBuffer* Commands() const { return CommandBuffer; }
		SDL_GPURenderPass* Handle() const { return Pass; }
		int Width() const { return TargetWidth; }
		int Height() const { return TargetHeight; }

		/** What is drawn next covers the pixels of Area alone, placed on the whole target; false when none of them lies on it. */
		bool SetArea(const SDL_Rect& Area) const;
		/** What is drawn next has Area for its own target. */
		bool SetTarget(const SDL_Rect& Area) const;

	private:
		SDL_GPUCommandBuffer* CommandBuffer;
		SDL_GPURenderPass* Pass;
		int TargetWidth;
		int TargetHeight;
	};
}
