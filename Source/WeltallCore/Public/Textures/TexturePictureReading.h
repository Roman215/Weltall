#pragma once

#include "Foundation/Report.h"
#include "Foundation/Types.h"
#include "Scene/ScenePictures.h"
#include "Textures/TextureFiles.h"

#include <filesystem>
#include <memory>

namespace Weltall
{
	/** The largest file read as a picture. */
	inline constexpr int64 MaxTexturePictureBytes = 128LL * 1024 * 1024;

	/** A texture pack's picture as RGBA, whichever of its formats the file holds (ReadPictureFile). Null, with a warning, when it cannot be read. Any thread. */
	WELTALLCORE_API std::shared_ptr<FTextureModImage> ReadTexturePicture(const std::filesystem::path& Root, const FTextureFile& File, const FReportLine& Report);

	/** A picture in Xenogears HD's BC7 as its blocks (FTextureModImage::Blocks). Null, with a warning, when it cannot be read. Any thread. */
	WELTALLCORE_API std::shared_ptr<FTextureModImage> ReadTexturePictureBlocks(const std::filesystem::path& Root, const FTextureFile& File, int64 MaxPixels,
		const FReportLine& Report);
}
