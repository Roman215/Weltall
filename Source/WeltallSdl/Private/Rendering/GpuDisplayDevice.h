#pragma once

#include "Display/DisplayDevice.h"
#include "Textures/SurfaceAtlas.h"

#include <SDL3/SDL_gpu.h>

#include <memory>

namespace Weltall
{
	class FTextureModLibrary;
}

namespace Weltall::Sdl
{
	class FFineGlyphTextures;

	/** What the game's display keeps on SDL's GPU device, which must outlive all of it, as must InPacks. FFrameRenderer draws with it. */
	class FGpuDisplayDevice final : public IDisplayDevice
	{
	public:
		FGpuDisplayDevice(SDL_GPUDevice* InDevice, FTextureModLibrary& InPacks);

		/** What Device has for texture packs' whole surfaces, for the library of them. */
		static FSurfaceAtlas SurfaceAtlas(SDL_GPUDevice* Device);

		std::shared_ptr<IDisplayVram> MakeVram() override;
		std::shared_ptr<IDisplayMovieLine> MakeMovieLine(const FMovieSubtitlePicture& Line, int32 Width, int32 Height) override;
		std::shared_ptr<IDisplayMoviePicture> MakeMoviePicture(const std::shared_ptr<const FMdecPicture>& Picture, EMovieFilter Filter,
			std::shared_ptr<IDisplayMovieLine> Line) override;
		std::shared_ptr<const IDisplaySceneMesh> MakeSceneMesh(FFieldSceneMesh Mesh) override;
		std::shared_ptr<IDisplayPicture> MakePicture(FDisplayFrame Shown) override;
		std::shared_ptr<IDisplayBuffers> MakeBuffers() override;
		IScenePictures* Packs() override;

	private:
		SDL_GPUDevice* Device;
		std::shared_ptr<FFineGlyphTextures> Fonts;
		FTextureModLibrary& TexturePacks;
	};
}
