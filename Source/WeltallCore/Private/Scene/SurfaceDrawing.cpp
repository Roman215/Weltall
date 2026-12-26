#include "Scene/SurfaceDrawing.h"

#include "Scene/FieldSceneDraw.h"

namespace Weltall
{
	bool FDrawnSurfaces::Take(IScenePictures& Packs, uint32 File, FFieldSceneDraw& Draw)
	{
		if (const auto Known = Asked.find(File); Known != Asked.end()) return Known->second;
		const std::shared_ptr<const FTextureModImage> Image = Packs.FindSurface(File).Image;
		// A byte for each pixel the pack has of it, as blocks or halved (FSurfaceAtlas).
		const int64 Size = Image ? Image->Bytes() : 0;
		const bool bTaken = Image && Pixels + Size <= Packs.MostSurfacePixels();
		Asked.emplace(File, bTaken);
		if (bTaken)
		{
			Pixels += Size;
			Draw.Pictures.push_back({SurfaceDrawing::RegionOf(File), Image});
		}
		return bTaken;
	}
}
