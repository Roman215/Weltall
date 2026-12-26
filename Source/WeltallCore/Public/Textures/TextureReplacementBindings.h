#pragma once

#include "Graphics/TexturePictures.h"
#include "Graphics/TextureRegion.h"
#include "Graphics/Vram.h"
#include "Scene/ScenePictures.h"

#include <array>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

namespace Weltall
{
	class FTextureModLibrary;

	/** A region a frame draws with a replacement: its picture, and the colours its CLUT held when the two were matched. */
	struct FBoundTextureRegion
	{
		FTextureRegion Region;
		std::shared_ptr<const FTextureModImage> Image;
		/** Null for a direct page. */
		std::shared_ptr<const std::vector<uint16>> Palette;
		/** The CLUT has held other colours since: the drawing follows them. */
		bool bFollowsColors = false;

		bool operator==(const FBoundTextureRegion&) const = default;
	};

	/**
	 * Which replacement each region a frame draws stands for: a replacement of its own key, else the picture Beetle PSX HW
	 * texture packs give the uploads under it (FTextureModLibrary::FindPacked), else what was learned (below). A region's
	 * texels are read again only when VRAM under them changes; its CLUT's colours whenever they change. A region keeps its
	 * replacement while only its colours change (a fade, palette animation), unless another replacement stands for the new
	 * colours: the drawing then follows the colours from the matched ones. A region of the same indices as one that has
	 * matched a replacement (the same picture through another CLUT: a fog level, a colour variant) takes that replacement,
	 * following its colours from the matched ones, unless one stands for its own colours. The pictures VRAM holds teach
	 * their own colours the same way, drawn or not, so that a picture drawn through colours the game made of its own takes
	 * the replacement made for it. A model's picture finds its replacement by its key as the model's load left it
	 * (FTexturePictureSeed::Key) and teaches it to whatever texels the model's own animations write over it, so the
	 * replacement stays on through them. A replacement being read is drawn once it arrives, in the frame that asked for it
	 * when it arrives within a short wait; until then the region draws its original, or the replacement whose colours it was
	 * following. A new picture is captured once its texels have stayed the same for a frame. The game's thread's.
	 */
	class FTextureReplacementBindings
	{
	public:
		/** Whether a region may not be replaced; true for colours of its own rather than its view's CLUT. */
		using FIsExcluded = std::function<bool(const FTextureRegion& Region, bool bOwnColors)>;

		explicit FTextureReplacementBindings(FTextureModLibrary& InLibrary) : Library(InLibrary) {}

		/**
		 * Binds the frame's regions, in order of precedence, skipping the excluded: IsExcluded is asked of each region, and of
		 * each picture VRAM holds and each of ModelSeeds with colours of their own. The seeds teach as the pictures do.
		 * DrawnPictures are bound as they are, each to its own view. True when the bound set changed.
		 */
		WELTALLCORE_API bool Follow(const FVram& Vram, std::span<const FTextureRegion> Regions, std::span<const FTexturePictureSeed> ModelSeeds,
			std::span<const FDrawnPicture> DrawnPictures, const FIsExcluded& IsExcluded);
		std::span<const FBoundTextureRegion> Bound() const { return Current; }
		/** Forgets every binding: nothing is bound until the next Follow. */
		WELTALLCORE_API void Reset();

		/** The largest picture bound, in pixels: what the GPU's atlas holds at most. */
		static constexpr int64 MaxPixels = 8192LL * 8192;

	private:
		struct FRegionId
		{
			uint32 Lineage = 0;
			FTextureRegion Region;

			bool operator==(const FRegionId&) const = default;
		};

		struct FHashRegionId
		{
			std::size_t operator()(const FRegionId& Id) const;
		};

		struct FBinding
		{
			FTextureRegionTexels Texels;
			uint64 Key = 0;
			/** A picture's: the key its replacement is found by, a model's as its load left it, else Key. */
			uint64 Named = 0;
			uint32 UnitsRevision = 0;
			uint32 ClutRevision = 0;
			/** VRAM's own when it was last looked at: while that is the same, so are the others. */
			uint32 VramRevision = 0;
			uint64 LastFrame = 0;
			/** The revision of what has been learned when it was last bound. */
			uint64 LearnedSeen = 0;
			bool bRead = false;
			bool bCapturePending = false;
			/** Its replacement is being read. */
			bool bPending = false;
			std::shared_ptr<const FTextureModImage> Image;
			std::shared_ptr<const std::vector<uint16>> Palette;
			/** FBoundTextureRegion::bFollowsColors, with the palette and the CLUT's revision it was last told by. */
			bool bFollowsColors = false;
			const std::vector<uint16>* Compared = nullptr;
			uint32 ComparedRevision = 0;
		};

		/** A replacement an index image matched, with the colours it matched through. */
		struct FLearned
		{
			std::shared_ptr<const FTextureModImage> Image;
			std::shared_ptr<const std::vector<uint16>> Palette;
		};

		using FBindings = std::unordered_map<FRegionId, FBinding, FHashRegionId>;

		void Bind(FBinding& Binding, const FVram& Vram, const FTextureRegion& Region, bool bKeepOnMiss);
		void Teach(uint64 Indices, const std::shared_ptr<const FTextureModImage>& Image, const std::shared_ptr<const std::vector<uint16>>& Palette);
		void FollowPictures(const FVram& Vram, std::span<const FTexturePictureSeed> ModelSeeds, bool bCapturing, const FIsExcluded& IsExcluded);
		void FollowPicture(const FVram& Vram, const FTexturePictureSeed& Seed, bool bCapturing, const FIsExcluded& IsExcluded);
		/** Takes the picture's replacement when there is one; it teaches its colours. */
		void FindPicture(FBinding& Picture, const FTextureRegion& Region);
		/** Asks again for this frame's pictures whose replacements were being read. */
		void RetryPictures();
		/** Whether the region's CLUT holds other colours than those its replacement was matched with, or has since. */
		bool FollowsColors(FBinding& Binding, const FVram& Vram, uint32 View);
		void Forget();

		FTextureModLibrary& Library;
		FBindings Bindings;
		/** The bindings of the regions this frame draws, in precedence. */
		std::vector<FBindings::value_type*> Drawn;
		/** The pictures' parts VRAM holds, by where they lie, and the colours each came with. */
		FBindings Pictures;
		std::vector<FTexturePictureSeed> Seeds;
		uint32 SeedsLineage = 0;
		uint32 SeedsRevision = 0;
		/** By the key of an index image's digest. */
		std::unordered_map<uint64, FLearned> Learned;
		uint64 LearnedRevision = 1;
		std::array<uint16, 256> Colors{};
		std::vector<FBoundTextureRegion> Current;
		std::vector<FBoundTextureRegion> Next;
		uint64 Frame = 0;
		uint64 Generation = std::numeric_limits<uint64>::max();
	};
}
