#include "Rendering/DisplayPictures.h"

#include "Kit/Gpu/GpuTextures.h"
#include "Scene/BattleScreenWaveDraw.h"

namespace Weltall::Sdl
{
	namespace
	{
		constexpr SDL_GPUTextureUsageFlags PictureUsage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
	}

	SDL_GPUTexture* FPictureTextures::Drawn(EPictureUse Use, const FFramePlace& Place) const
	{
		const FKept& Kept = Uses[static_cast<std::size_t>(Use)];
		return Kept.Place == Place ? Kept.Texture.Get() : nullptr;
	}

	SDL_GPUTexture* FPictureTextures::Make(EPictureUse Use, const FFramePlace& Place, SDL_GPUDevice* Device, SDL_GPUTextureFormat Format)
	{
		FKept& Kept = Uses[static_cast<std::size_t>(Use)];
		Kept = {SdlKit::MakeTexture(Device, Format, Place.Width, Place.Height, PictureUsage), Place};
		return Kept.Texture.Get();
	}

	FPictureBuffers::FPictureBuffers() = default;
	FPictureBuffers::~FPictureBuffers() = default;

	bool FPictureBuffers::Fit(const FFramePlace& Place, SDL_GPUDevice* Device, SDL_GPUTextureFormat Format)
	{
		if (Textures[0] && Textures[1] && Drawn == Place)
		{
			return false;
		}
		Drawn = Place;
		for (SdlKit::FGpuTexture& Texture : Textures)
		{
			Texture = SdlKit::MakeTexture(Device, Format, Place.Width, Place.Height, PictureUsage);
		}
		return Textures[0] && Textures[1];
	}
}
