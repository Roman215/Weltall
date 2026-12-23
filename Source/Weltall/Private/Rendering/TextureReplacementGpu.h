#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"
#include "Textures/TextureReplacementTables.h"

/** What the shaders read of the replacements (TextureReplacements.ush). Rendering thread. */
struct FTextureReplacementResources
{
	FTextureRHIRef Views;
	FTextureRHIRef RegionMaps;
	FTextureRHIRef Regions;
	FTextureRHIRef Palettes;
	/** The atlas of RGBA pictures, and that of those that are BC7 blocks. */
	FTextureRHIRef Atlases[2];
	uint32 ViewMask = 0;
	uint32 ViewCount = 0;
};

/** The textures the shaders find replacements in (Weltall::FTextureReplacementTables). */
class FTextureReplacementGpu
{
public:
	/** Sends what changed; the frames queued after it draw with it. Game thread. */
	void Send(Weltall::FTextureReplacementUploads&& Uploads);

	/** Rendering thread. */
	const FTextureReplacementResources& Resources() const { return Gpu; }
	void InitRHI(FRHICommandListBase& RHICmdList);
	void ReleaseRHI();

private:
	FTextureReplacementResources Gpu;
};
