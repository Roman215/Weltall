#include "Scene/SurfaceDrawing.h"

#include "Scene/FieldSceneDraw.h"

namespace Weltall
{
	bool FDrawnSurfaces::Take(IScenePictures& Packs, uint32 File, FFieldSceneDraw& Draw)
	{
		if (const auto Known = Asked.find(File); Known != Asked.end()) return Known->second;
		const std::shared_ptr<const FTextureModImage> Image = Packs.FindSurface(File).Image;
		const int64 Size = Image ? static_cast<int64>(Image->Width) * Image->Height : 0;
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
