#pragma once

#include "Foundation/Types.h"

namespace Weltall
{
	/** The atlas in which a GPU keeps the pictures of whole surfaces a frame draws from texture packs, which come as BC7 blocks. */
	struct FSurfaceAtlas
	{
		/** Its tiles across, a power of two, and the most it grows to down (ReplacementTextures::TileSize pixels each way). */
		int32 Columns = 0;
		int32 MostRows = 0;
		/** Of the blocks as they come. A GPU that does not read them has pixels, each picture's at half its size each way: as many bytes. */
		bool bBlocks = false;
		/** How many pixels of pictures, at their own size, one frame may draw: what it holds for certain, whatever their sides leave unused of its tiles. */
		int64 MostPixels = 0;
	};

	/** That of a GPU whose textures are MostTextureSize a side at most. */
	WELTALLCORE_API FSurfaceAtlas SurfaceAtlasFor(int32 MostTextureSize, bool bReadsBc7);
}
