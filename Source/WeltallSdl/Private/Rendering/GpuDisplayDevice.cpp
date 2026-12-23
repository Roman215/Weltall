#include "Rendering/GpuDisplayDevice.h"

#include "Kit/Gpu/GpuTextures.h"
#include "Rendering/DisplayPictures.h"
#include "Rendering/MovieTextures.h"
#include "Rendering/SceneMesh.h"
#include "Rendering/VramTexture.h"
#include "Scene/FieldSceneDraw.h"
#include "Textures/TextureModLibrary.h"
#include "Textures/TextureReplacementTables.h"

#include <utility>

namespace Weltall::Sdl
{
	FGpuDisplayDevice::FGpuDisplayDevice(SDL_GPUDevice* InDevice, FTextureModLibrary& InPacks)
		: Device(InDevice), Fonts(std::make_shared<FFineGlyphTextures>()), TexturePacks(InPacks)
	{
	}

	int64 FGpuDisplayDevice::MostBlockPixels(SDL_GPUDevice* Device)
	{
		return MostTextureBlockPixels(SdlKit::MostTextureSize, SDL_GPUTextureSupportsFormat(Device, SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM, SDL_GPU_TEXTURETYPE_2D,
			SDL_GPU_TEXTUREUSAGE_SAMPLER));
	}

	IScenePictures* FGpuDisplayDevice::Packs()
	{
		return TexturePacks.IsReplacing() ? &TexturePacks : nullptr;
	}

	std::shared_ptr<IDisplayVram> FGpuDisplayDevice::MakeVram()
	{
		return std::make_shared<FVramTexture>(Device, Fonts, TexturePacks);
	}

	std::shared_ptr<IDisplayMovieLine> FGpuDisplayDevice::MakeMovieLine(const FMovieSubtitlePicture& Line, int32 Width, int32 Height)
	{
		return std::make_shared<FMovieLineTexture>(Line, Width, Height);
	}

	std::shared_ptr<IDisplayMoviePicture> FGpuDisplayDevice::MakeMoviePicture(const std::shared_ptr<const FMdecPicture>& Picture, EMovieFilter Filter,
		std::shared_ptr<IDisplayMovieLine> Line)
	{
		return std::make_shared<FMoviePictureTexture>(Picture, Filter, std::static_pointer_cast<FMovieLineTexture>(std::move(Line)));
	}

	std::shared_ptr<const IDisplaySceneMesh> FGpuDisplayDevice::MakeSceneMesh(FFieldSceneMesh Mesh)
	{
		return std::make_shared<FSceneMesh>(std::move(Mesh));
	}

	std::shared_ptr<IDisplayPicture> FGpuDisplayDevice::MakePicture(FDisplayFrame Shown)
	{
		return std::make_shared<FPictureTextures>(std::move(Shown));
	}

	std::shared_ptr<IDisplayBuffers> FGpuDisplayDevice::MakeBuffers()
	{
		return std::make_shared<FPictureBuffers>();
	}
}
