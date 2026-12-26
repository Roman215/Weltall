#include "Rendering/TextureMods.h"

#include "Misc/CoreDelegates.h"
#include "PixelFormat.h"
#include "RHIGlobals.h"
#include "Textures/SurfaceAtlas.h"
#include "WeltallLog.h"

Weltall::FTextureModLibrary& TextureMods()
{
	static const TUniquePtr<Weltall::FTextureModLibrary> Library = []()
	{
		const Weltall::FSurfaceAtlas Surfaces = Weltall::SurfaceAtlasFor(static_cast<Weltall::int32>(GMaxTextureDimensions), GPixelFormats[PF_BC7].Supported);
		TUniquePtr<Weltall::FTextureModLibrary> Made = MakeUnique<Weltall::FTextureModLibrary>(LogReport, Surfaces);
		// Its threads must end while the engine and its log are still there.
		FCoreDelegates::OnPreExit.AddLambda([Mods = Made.Get()]() { Mods->Finish(); });
		return Made;
	}();
	return *Library;
}
