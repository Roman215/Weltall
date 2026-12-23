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

	std::shared_ptr<FTextureModImage> ReadTexturePictureBlocks(const std::filesystem::path& Root, const FTextureFile& File, int64 MaxPixels, const FReportLine& Report)
	{
		const std::optional<std::vector<uint8>> Bytes = File.Read(Root, MaxTexturePictureBytes, Report);
		if (!Bytes)
		{
			return nullptr;
		}
		auto Read = ReadBc7Blocks(*Bytes, MaxPixels);
		if (!Read)
		{
			Report(EReport::Warning, "Cannot read texture replacement: " + File.Name() + ": " + Read.Error().Message);
			return nullptr;
		}
		const std::shared_ptr<FTextureModImage> Picture = std::make_shared<FTextureModImage>();
		Picture->Width = Read->Width;
		Picture->Height = Read->Height;
		Picture->Blocks = std::move(Read->Blocks);
		return Picture;
	}
}
