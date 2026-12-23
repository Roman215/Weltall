#pragma once

#include "Graphics/FloatVectors.h"
#include "Graphics/SurfacePictures.h"
#include "Scene/ScenePictures.h"

#include <map>

namespace Weltall
{
	struct FFieldSceneDraw;

	/** What a polygon of a whole surface's picture is drawn with: through the picture's own view, its texels the picture's shares. */
	namespace SurfaceDrawing
	{
		inline constexpr int32 TexelsAcross = 256;
		inline constexpr uint32 LastTexel = 0xFFFF;

		/** The view of a picture by its file's number (IScenePictures::FindSurface). */
		inline uint32 ViewOf(uint32 File) { return FDrawnPicture::FirstSurfaceView + File; }
		inline FTextureRegion RegionOf(uint32 File) { return WholeTextureView(ViewOf(File)); }
		/** Where a vertex, as the model holds it, lies on the picture. */
		inline FFloat2 TexelOf(const FSurfacePicture& Picture, const FGteVector& Vertex)
		{
			const std::array<float, 2> Place = Picture.Place(Vertex);
			return FFloat2(Place[0], Place[1]) * static_cast<float>(TexelsAcross);
		}
	}

	/** The surfaces' pictures one frame's drawing asks for, as many as the GPU has room for, the first asked for first. */
	class FDrawnSurfaces
	{
	public:
		/** Whether the frame draws a file's picture: it has been read, and there is room for it. It is then among the drawing's pictures. */
		bool Take(IScenePictures& Packs, uint32 File, FFieldSceneDraw& Draw);

	private:
		std::map<uint32, bool> Asked;
		int64 Pixels = 0;
	};
}
