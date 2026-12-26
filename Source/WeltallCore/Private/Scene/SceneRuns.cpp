#include "Scene/SceneRuns.h"

#include "Graphics/TextureUpscale.h"
#include "Scene/ScenePictures.h"

namespace Weltall
{
	void AddSceneRun(std::vector<FFieldDrawRun>& Runs, const FFieldDrawRun& Run, bool bJoinable)
	{
		if (bJoinable && !Runs.empty())
		{
			FFieldDrawRun& Last = Runs.back();
			if (Last.Pass == Run.Pass && Last.Blend == Run.Blend && Last.Depth == Run.Depth && Last.bDepthWrite == Run.bDepthWrite && Last.Rule == Run.Rule
				&& Last.bWhole == Run.bWhole && Last.FirstVertex + Last.VertexCount == Run.FirstVertex)
			{
				Last.VertexCount += Run.VertexCount;
				return;
			}
		}
		Runs.push_back(Run);
	}

	uint8 SceneTexelKinds(const FFieldScenePolygonState& State, const FFieldSceneDraw& Draw, FTexelKindCache& TexelKinds, uint32 MeshPolygon)
	{
		if (State.Texture == NoTextureView)
		{
			return TexelKinds::Any;
		}
		if (FDrawnPicture::IsView(State.Texture))
		{
			// A surface's picture has no holes, a sprite's frame has.
			return State.Texture >= FDrawnPicture::FirstSurfaceView ? TexelKinds::Plain : TexelKinds::Any;
		}
		const EFieldTextureFilter Filter = (State.Flags & FieldPolygonFlags::Sprite) != 0 ? Draw.SpriteFilter : Draw.Filter;
		const FTexelRect Rect{static_cast<uint8>(State.TexelMin), static_cast<uint8>(State.TexelMin >> 8), static_cast<uint8>(State.TexelMax),
			static_cast<uint8>(State.TexelMax >> 8)};
		// A window's texels wrap: only its CLUT tells.
		return TexelKinds.Kinds(State.Texture, Rect, Filter == EFieldTextureFilter::Upscaled ? TextureUpscale::Reach : 0, (State.Flags & FieldPolygonFlags::Window) != 0,
			Filter != EFieldTextureFilter::Nearest, MeshPolygon);
	}
}
