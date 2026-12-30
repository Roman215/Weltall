#pragma once

#include "Foundation/Types.h"
#include "Graphics/SpriteFramePictures.h"
#include "Graphics/Vram.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace Weltall
{
	/**
	 * A frame that is found by what its parts show alone, wherever they lie: where the game moves a sprite off its place or
	 * turns its parts (a Deathblow, a throw), its frame has no name of its own among the pictures.
	 */
	struct FSpriteFramePose
	{
		struct FPart
		{
			/** The digest of its texels, the least of the four ways to turn them, and that way: bit 0 across, bit 1 down. */
			uint64 Shown = 0;
			uint8 Way = 0;
			/** Where the picture shows it, in the frame's own pixels: left, top, right, bottom. */
			std::array<int16, 4> Edges{};
			/** Where its middle lies in a picture drawn turned. */
			std::array<float, 2> Middle{};
		};

		FSpriteFramePicture Picture;
		std::vector<FPart> Parts;
		/** The picture shows the parts turned as the game turns them, not upright in their edges. */
		bool bDrawnTurned = false;
	};

	/** The frames a pack finds by their parts, and where a picture of theirs goes. */
	class FSpriteFramePoses
	{
	public:
		std::size_t Num() const { return Count; }
		/** Adds a frame under the digest of what its parts show. */
		WELTALLCORE_API void Add(uint64 Parts, FSpriteFramePose Pose);

		struct FFound
		{
			FSpriteFramePicture Picture;
			/** Where the picture's corners lie, as FSpriteFrameLookup has them. */
			FSpriteCorners Corners{};
			/** What each part shows of the picture where they lie too far apart for the whole of it; else empty. */
			std::vector<FSpriteCorners> Cuts;
		};

		/** The frame these parts are, laid where they lie now: of several, the one they lie most alike. None where no frame has these parts. */
		WELTALLCORE_API std::optional<FFound> Find(const FVram& Vram, std::span<const FSpriteQuad* const> Quads, EVramUnits Whose = EVramUnits::Shown) const;

	private:
		std::unordered_map<uint64, std::vector<FSpriteFramePose>> Poses;
		std::size_t Count = 0;
	};
}
