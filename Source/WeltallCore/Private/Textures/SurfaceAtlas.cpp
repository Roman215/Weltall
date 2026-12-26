#include "Textures/SurfaceAtlas.h"

#include "Textures/TextureReplacementTables.h"

#include <algorithm>
#include <bit>

namespace Weltall
{
	FSurfaceAtlas SurfaceAtlasFor(int32 MostTextureSize, bool bReadsBc7)
	{
		using namespace ReplacementTextures;
		// 256 MiB at its largest either way.
		const int32 MostTiles = std::min(bReadsBc7 ? 256 : 128, MostTextureSize / TileSize);
		if (MostTiles <= 0)
		{
			return {};
		}
		FSurfaceAtlas Atlas;
		Atlas.Columns = static_cast<int32>(std::bit_floor(static_cast<uint32>(MostTiles)));
		Atlas.MostRows = MostTiles;
		Atlas.bBlocks = bReadsBc7;
		Atlas.MostPixels = static_cast<int64>(Atlas.Columns) * Atlas.MostRows * TileSize * TileSize / 4 * 3 * (bReadsBc7 ? 1 : 4);
		return Atlas;
	}
}
