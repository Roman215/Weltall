#include "Kit/Gpu/WindowGpu.h"

#include "Kit/Gpu/Gpu.h"
#include "Kit/Gpu/PictureFile.h"
#include "Kit/Window.h"

#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

namespace SdlKit
{
	namespace
	{
		constexpr Uint32 HiddenFrameMilliseconds = 16;
		/** A window that is being changed may cost some frames; a GPU that is lost takes none anymore. */
		constexpr int MostRefused = 120;
	}

	std::unique_ptr<FWindowGpu> FWindowGpu::Create(SDL_Window* Window)
	{
		SDL_GPUDevice* Device = CreateGpuDevice();
		if (Device == nullptr)
		{
			return nullptr;
		}
		const bool bShows = SDL_ClaimWindowForGPUDevice(Device, Window);
		if (!bShows && !IsUnattended())
		{
			SDL_DestroyGPUDevice(Device);
			return nullptr;
		}
		return std::unique_ptr<FWindowGpu>(new FWindowGpu(Window, Device, bShows));
	}

	FWindowGpu::~FWindowGpu()
	{
		if (bShows)
		{
			SDL_ReleaseWindowFromGPUDevice(Made, Window);
		}
		Unseen = {};
		SDL_DestroyGPUDevice(Made);
	}

	SDL_GPUTextureFormat FWindowGpu::Format() const
	{
		return bShows ? SDL_GetGPUSwapchainTextureFormat(Made, Window) : PictureFormat;
	}

	SDL_GPUTexture* FWindowGpu::UnseenPicture(Uint32& Width, Uint32& Height)
	{
		int WindowWidth = 0;
		int WindowHeight = 0;
		SDL_GetWindowSizeInPixels(Window, &WindowWidth, &WindowHeight);
		Width = static_cast<Uint32>(WindowWidth);
		Height = static_cast<Uint32>(WindowHeight);
		if (!Unseen || Width != UnseenWidth || Height != UnseenHeight)
		{
			Unseen = MakeTexture(Made, PictureFormat, WindowWidth, WindowHeight, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
			UnseenWidth = Width;
			UnseenHeight = Height;
		}
		return Unseen.Get();
	}

	bool FWindowGpu::Draw(const FDrawFrame& DrawFrame)
	{
		SDL_GPUCommandBuffer* Commands = SDL_AcquireGPUCommandBuffer(Made);
		if (Commands == nullptr)
		{
			return false;
		}
		SDL_GPUTexture* Target = nullptr;
		Uint32 Width = 0;
		Uint32 Height = 0;
		bool bTaken = true;
		if (bShows)
		{
			bTaken = SDL_WaitAndAcquireGPUSwapchainTexture(Commands, Window, &Target, &Width, &Height);
		}
		else
		{
			Target = UnseenPicture(Width, Height);
		}
		if (Target != nullptr)
		{
			DrawFrame(Commands, Target, static_cast<int>(Width), static_cast<int>(Height));
		}
		bTaken = SDL_SubmitGPUCommandBuffer(Commands) && bTaken;
		Refused = bTaken ? 0 : Refused + 1;
		if (!bShows || Target == nullptr || !bTaken)
		{
			SDL_Delay(HiddenFrameMilliseconds);
		}
		return Refused < MostRefused;
	}
}
