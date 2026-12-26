#include "Textures/TexturePictureReading.h"

#include "Graphics/Bc7.h"
#include "Graphics/PictureFile.h"

namespace Weltall
{
	std::shared_ptr<FTextureModImage> ReadTexturePicture(const std::filesystem::path& Root, const FTextureFile& File, const FReportLine& Report)
	{
		// As many as a picture's bytes, four a pixel, can be counted in 32 bits.
		constexpr int64 MostPicturePixels = 0x7FFFFFFF / 4;
		const std::optional<std::vector<uint8>> Bytes = File.Read(Root, MaxTexturePictureBytes, Report);
		if (!Bytes)
		{
			return nullptr;
		}
		auto Read = ReadPictureFile(*Bytes, MostPicturePixels);
		if (!Read)
		{
			Report(EReport::Warning, "Cannot decode texture replacement: " + File.Name() + ": " + Read.Error().Message);
			return nullptr;
		}
		const std::shared_ptr<FTextureModImage> Picture = std::make_shared<FTextureModImage>();
		Picture->Width = Read->Width;
		Picture->Height = Read->Height;
		Picture->Rgba = std::move(Read->Pixels);
		return Picture;
	}

	std::shared_ptr<FTextureModImage> ReadSurfacePicture(const std::filesystem::path& Root, const FTextureFile& File, const FSurfaceAtlas& Atlas, const FReportLine& Report)
	{
		const std::optional<std::vector<uint8>> Bytes = File.Read(Root, MaxTexturePictureBytes, Report);
		if (!Bytes)
		{
			return nullptr;
		}
		auto Read = ReadBc7Blocks(*Bytes, Atlas.MostPixels);
		if (!Read)
		{
			Report(EReport::Warning, "Cannot read texture replacement: " + File.Name() + ": " + Read.Error().Message);
			return nullptr;
		}
		const std::shared_ptr<FTextureModImage> Picture = std::make_shared<FTextureModImage>();
		Picture->bSurface = true;
		Picture->Width = Read->Width;
		Picture->Height = Read->Height;
		if (Atlas.bBlocks)
		{
			Picture->Blocks = std::move(Read->Blocks);
			return Picture;
		}
		FImageRgba8 Halved = DecodeBc7Halved(Read->Blocks, Read->Width, Read->Height);
		Picture->Width = Halved.Width;
		Picture->Height = Halved.Height;
		Picture->Rgba = std::move(Halved.Pixels);
		return Picture;
	}
}
