#include "Rendering/MovieTextures.h"

#include "Kit/Gpu/GpuTextures.h"
#include "Graphics/MovieCleanup.h"
#include "Media/MovieSubtitles.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <span>
#include <utility>

namespace Weltall::Sdl
{
	namespace
	{
		/** A sample, in the decoder's fractions, as a half float in 8-bit steps: the nearest, which up to 128 steps is the sample itself. */
		uint16 HalfOfSample(int16 Sample)
		{
			const uint16 Sign = Sample < 0 ? 0x8000 : 0;
			const uint32 Magnitude = static_cast<uint32>(Sample < 0 ? -static_cast<int32>(Sample) : static_cast<int32>(Sample));
			if (Magnitude == 0)
			{
				return Sign;
			}
			constexpr int32 MantissaBits = 10;
			constexpr int32 ExponentBias = 15;
			const int32 Highest = std::bit_width(Magnitude) - 1;
			uint32 Mantissa = Highest <= MantissaBits ? Magnitude << (MantissaBits - Highest)
				: (Magnitude + (1u << (Highest - MantissaBits - 1))) >> (Highest - MantissaBits);
			// The highest bit, which the format leaves out, adds one to the exponent, and so does a rounding up past it.
			const uint32 Exponent = static_cast<uint32>(Highest - MdecSampleFractionBits + ExponentBias - 1);
			return static_cast<uint16>(Sign | ((Exponent << MantissaBits) + Mantissa));
		}

		uint64 NextPictureNumber()
		{
			static uint64 Made = 0;
			return ++Made;
		}
	}

	FMovieLineTexture::FMovieLineTexture(const FMovieSubtitlePicture& Line, int32 InWidth, int32 InHeight)
		: Width(InWidth), Height(InHeight), Texels(static_cast<std::size_t>(InWidth) * static_cast<std::size_t>(InHeight) * 4)
	{
		const int32 Left = std::max(Line.X, 0);
		const int32 Right = std::min(Line.X + Line.Width, Width);
		for (int32 Row = std::max(Line.Y, 0); Row < std::min(Line.Y + Line.Height, Height) && Left < Right; ++Row)
		{
			std::memcpy(&Texels[static_cast<std::size_t>((Row * Width + Left) * 4)],
				&Line.Pixels[static_cast<std::size_t>(((Row - Line.Y) * Line.Width + Left - Line.X) * 4)], static_cast<std::size_t>((Right - Left) * 4));
		}
	}

	void FMovieLineTexture::Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy)
	{
		if (!Texels.empty())
		{
			Placed = SdlKit::MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, Width, Height, std::as_bytes(std::span(Texels)));
			Texels = {};
		}
	}

	FMoviePictureTexture::FMoviePictureTexture(std::shared_ptr<const FMdecPicture> InPicture, EMovieFilter InFilter, std::shared_ptr<FMovieLineTexture> InLine)
		: Picture(std::move(InPicture)), PictureFilter(InFilter), LineTexture(std::move(InLine)), PictureNumber(NextPictureNumber())
	{
		if (PictureFilter == EMovieFilter::Upscaled)
		{
			Cleaned = std::async(std::launch::async, [Decoded = Picture]()
			{
				FMdecPicture Clean = *Decoded;
				CleanMoviePicture(Clean);
				return Clean;
			});
		}
	}

	void FMoviePictureTexture::Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy)
	{
		if (LineTexture)
		{
			LineTexture->Upload(Device, Copy);
		}
		if (std::exchange(bUploaded, true))
		{
			return;
		}
		const int32 HalfWidth = Picture->Width / 2;
		const int32 HalfHeight = Picture->Height / 2;
		if (PictureFilter == EMovieFilter::Upscaled)
		{
			const FMdecPicture Clean = Cleaned.get();
			// The shaders read the chroma as four channels, the last two zero.
			std::vector<int16> Chroma(Clean.ChromaBlue.size() * 4);
			for (std::size_t Index = 0; Index < Clean.ChromaBlue.size(); ++Index)
			{
				Chroma[Index * 4] = Clean.ChromaBlue[Index];
				Chroma[Index * 4 + 1] = Clean.ChromaRed[Index];
			}
			LumaTexture = SdlKit::MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R16_INT, Picture->Width, Picture->Height, std::as_bytes(std::span(Clean.Luma)));
			ChromaTexture = SdlKit::MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_INT, HalfWidth, HalfHeight, std::as_bytes(std::span(Chroma)));
			return;
		}
		std::vector<uint16> Luma(Picture->Luma.size());
		std::transform(Picture->Luma.begin(), Picture->Luma.end(), Luma.begin(), HalfOfSample);
		std::vector<uint16> Chroma(Picture->ChromaBlue.size() * 2);
		for (std::size_t Index = 0; Index < Picture->ChromaBlue.size(); ++Index)
		{
			Chroma[Index * 2] = HalfOfSample(Picture->ChromaBlue[Index]);
			Chroma[Index * 2 + 1] = HalfOfSample(Picture->ChromaRed[Index]);
		}
		LumaTexture = SdlKit::MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R16_FLOAT, Picture->Width, Picture->Height, std::as_bytes(std::span(Luma)));
		ChromaTexture = SdlKit::MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT, HalfWidth, HalfHeight, std::as_bytes(std::span(Chroma)));
	}
}
