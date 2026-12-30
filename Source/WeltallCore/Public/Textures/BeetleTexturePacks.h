#pragma once

#include "Foundation/Report.h"
#include "Graphics/BeetleTextureNames.h"
#include "Graphics/Vram.h"
#include "Scene/ScenePictures.h"
#include "Textures/TextureFiles.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Weltall
{
	class FBeetlePictureCache;

	/**
	 * The pictures of Beetle PSX HW texture packs in a textures folder, and the making of a region's picture from them
	 * (BeetleTextureParts): each part of an upload under the region that a pack has a picture of, through the
	 * view's palette, is cut from that picture and laid where the part lies; whatever no picture covers is the region's own
	 * texels. A picture is its whole upload at a whole multiple of its size, the multiple its width over the upload's in
	 * units, and its alpha is each pixel's kind, as Beetle reads them: 0 leaves a hole, 255 is drawn opaque and anything
	 * between has the console's bit 15, blended where its polygon is semi-transparent. The picture made carries those kinds
	 * (FTextureModImage::bKindsFromAlpha), the region's own texels theirs. Pictures are PNG, JPEG, BMP, TGA, lossless WebP
	 * or Xenogears HD's BC7. The game's thread's, but for the makers it hands out.
	 */
	class FBeetleTexturePacks
	{
	public:
		WELTALLCORE_API explicit FBeetleTexturePacks(FReportLine InReport);

		/** A part of a region that a pack has a picture of. */
		struct FPart
		{
			FTextureFile File;
			FBeetleTexturePart Part;
		};

		/** The parts of a region that packs have pictures of, and the key of the picture made from them. */
		struct FCover
		{
			uint64 Key = 0;
			std::vector<FPart> Parts;
			/** They are of the game's colours, and the port shows the region in others: what gives them those. */
			FPictureRecolouring Recolouring = nullptr;
		};

		WELTALLCORE_API void Empty();
		/**
		 * Takes File for its name unless a file nearer the folder's top, or as near and earlier by path, has it, since Beetle
		 * reads only its pack's own folder and packs keep alternatives in folders within it. False when the name was taken.
		 */
		WELTALLCORE_API bool Add(const FBeetleTextureName& Name, FTextureFile File, int32 Depth);
		std::size_t Num() const { return Files.size(); }
		/** The name a pack has a picture of the part by, of whatever kind; none where none has. */
		WELTALLCORE_API std::optional<FBeetleTextureName> NameOf(const FBeetleTexturePart& Part) const;

		/** The kinds of upload whose pictures show (bit k for EVramUploadKind k); a part of another kind keeps its own texels. */
		void Show(uint8 Kinds) { ShownKinds = Kinds; }

		/** The region's parts that have pictures, none when none has; RegionKey is the region's own (TextureRegionKey). */
		WELTALLCORE_API std::optional<FCover> Cover(const FVram& Vram, const FTextureRegion& Region, uint64 RegionKey) const;

		/** Adds to Regions a region of the view for each part of Region that has a picture, as the part lies in it. */
		WELTALLCORE_API void AddPartRegions(const FVram& Vram, const FTextureRegion& Region, std::vector<FTextureRegion>& Regions) const;

		/**
		 * What makes the region's picture from its Cover on any thread: the region's own texels read now, the packs' pictures
		 * when called (each kept a while for the regions that share it), the whole at the largest of their scales up to 16
		 * times the region's, less where it would take more than MaxPixels. Null when no picture could be read.
		 */
		WELTALLCORE_API std::function<std::shared_ptr<FTextureModImage>()> Maker(const std::filesystem::path& Root, const FVram& Vram, const FTextureRegion& Region,
			FCover Cover, int64 MaxPixels) const;

		static constexpr int32 MaxScale = 16;

	private:
		struct FNamed
		{
			FTextureFile File;
			int32 Depth = 0;
		};

		/** The region's parts that have pictures, by the colours shown, or where none has one by the game's. */
		FCover PartsOf(const FVram& Vram, const FTextureRegion& Region) const;
		/** The file of a part's picture and the name it has, none where no pack has one. */
		const FTextureFile* FileOf(const FBeetleTexturePart& Part, FBeetleTextureName& Name) const;

		FReportLine Report;
		std::unordered_map<uint64, FNamed> Files;
		uint8 ShownKinds = 0xFF;
		std::shared_ptr<FBeetlePictureCache> Pictures;
		/** The files a cover has used, each reported the first time. */
		mutable std::unordered_set<uint64> Used;
	};
}
