#include "Kit/Gpu/RenderPass.h"

#include <algorithm>

namespace SdlKit
{
	namespace
	{
		SDL_GPUColorTargetInfo ColorOf(SDL_GPUTexture* Texture, SDL_GPULoadOp Load)
		{
			SDL_GPUColorTargetInfo Color{};
			Color.texture = Texture;
			Color.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
			Color.load_op = Load;
			Color.store_op = SDL_GPU_STOREOP_STORE;
			return Color;
		}

		SDL_GPUViewport ViewportOf(const SDL_Rect& Area)
		{
			return {static_cast<float>(Area.x), static_cast<float>(Area.y), static_cast<float>(Area.w), static_cast<float>(Area.h), 0.0f, 1.0f};
		}
	}

	FRenderPass::FRenderPass(SDL_GPUCommandBuffer* InCommands, const SDL_GPUColorTargetInfo& Color, int InWidth, int InHeight,
		const SDL_GPUDepthStencilTargetInfo* Depth)
		: CommandBuffer(InCommands), Pass(SDL_BeginGPURenderPass(InCommands, &Color, 1, Depth)), TargetWidth(InWidth), TargetHeight(InHeight)
	{
	}

	FRenderPass FRenderPass::Over(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Texture, int Width, int Height)
	{
		return FRenderPass(Commands, ColorOf(Texture, SDL_GPU_LOADOP_LOAD), Width, Height);
	}

	FRenderPass FRenderPass::OnBlack(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Texture, int Width, int Height)
	{
		return FRenderPass(Commands, ColorOf(Texture, SDL_GPU_LOADOP_CLEAR), Width, Height);
	}

	FRenderPass::~FRenderPass()
	{
		SDL_EndGPURenderPass(Pass);
	}

	bool FRenderPass::SetArea(const SDL_Rect& Area) const
	{
		const int Left = std::max(Area.x, 0);
		const int Top = std::max(Area.y, 0);
		const SDL_Rect Scissor{Left, Top, std::min(Area.x + Area.w, TargetWidth) - Left, std::min(Area.y + Area.h, TargetHeight) - Top};
		if (Scissor.w <= 0 || Scissor.h <= 0)
		{
			return false;
		}
		const SDL_GPUViewport Viewport = ViewportOf({0, 0, TargetWidth, TargetHeight});
		SDL_SetGPUViewport(Pass, &Viewport);
		SDL_SetGPUScissor(Pass, &Scissor);
		return true;
	}

	bool FRenderPass::SetTarget(const SDL_Rect& Area) const
	{
		if (!SetArea(Area))
		{
			return false;
		}
		const SDL_GPUViewport Viewport = ViewportOf(Area);
		SDL_SetGPUViewport(Pass, &Viewport);
		return true;
	}
}
