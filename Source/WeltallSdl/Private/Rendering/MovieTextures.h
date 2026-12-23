#pragma once

#include "Display/DisplayDevice.h"
#include "Kit/Gpu/GpuResource.h"
#include "Graphics/Mdec.h"

#include <future>
#include <memory>
#include <vector>

namespace Weltall::Sdl
{
	/** A movie's subtitle line on the GPU: a texture as large as the movie's picture, clear around the line, its colour premultiplied. */
	class FMovieLineTexture final : public IDisplayMovieLine
	{
	public:
		FMovieLineTexture(const FMovieSubtitlePicture& Line, int32 InWidth, int32 InHeight);

		/** Sends the line, the first time. */
		void Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy);
		SDL_GPUTexture* Texture() const { return Placed.Get(); }

	private:
		int32 Width;
		int32 Height;
		std::vector<uint8> Texels;
		SdlKit::FGpuTexture Placed;
	};

	/**
	 * A decoded movie picture on the GPU as its filter takes it. Smooth: its luma plane, and its two chroma planes at half
	 * resolution, in 8-bit steps, filterable for scaling. Upscaled: the picture cleaned of its compression's traces on a
	 * worker thread, as the decoder's integers, which FMovieRenderer upscales.
	 */
	class FMoviePictureTexture final : public IDisplayMoviePicture
	{
	public:
		FMoviePictureTexture(std::shared_ptr<const FMdecPicture> InPicture, EMovieFilter InFilter, std::shared_ptr<FMovieLineTexture> InLine);

		/** Sends the planes, the first time. */
		void Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy);

		EMovieFilter Filter() const { return PictureFilter; }
		int32 Width() const { return Picture->Width; }
		int32 Height() const { return Picture->Height; }
		int32 QuantScale() const { return Picture->QuantScale; }
		/** One of its own, never 0. */
		uint64 Number() const { return PictureNumber; }
		/** The planes; null before they were sent, or where the GPU could not hold them. */
		SDL_GPUTexture* Luma() const { return LumaTexture.Get(); }
		SDL_GPUTexture* Chroma() const { return ChromaTexture.Get(); }
		/** The subtitle line over it, null without one. */
		SDL_GPUTexture* Line() const { return LineTexture ? LineTexture->Texture() : nullptr; }

	private:
		std::shared_ptr<const FMdecPicture> Picture;
		EMovieFilter PictureFilter;
		std::shared_ptr<FMovieLineTexture> LineTexture;
		uint64 PictureNumber;
		/** Upscaled's picture as it comes cleaned. */
		std::future<FMdecPicture> Cleaned;
		SdlKit::FGpuTexture LumaTexture;
		SdlKit::FGpuTexture ChromaTexture;
		bool bUploaded = false;
	};
}
