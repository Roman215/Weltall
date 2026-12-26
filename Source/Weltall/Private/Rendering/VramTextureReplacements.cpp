#include "Rendering/VramTexture.h"

#include "Graphics/TextureRegion.h"
#include "RHIGlobals.h"
#include "Rendering/TextureMods.h"
#include "TextureReplacementGpu.h"
#include "Textures/TextureReplacements.h"

FVramTexture::FVramTexture()
	: BoundReplacements(MakeUnique<Weltall::FTextureReplacements>(TextureMods(), static_cast<Weltall::int32>(GMaxTextureDimensions))),
	ReplacementGpu(MakeUnique<FTextureReplacementGpu>())
{
}

FVramTexture::~FVramTexture() = default;

const FTextureReplacementResources& FVramTexture::Replacements() const
{
	return ReplacementGpu->Resources();
}

bool FVramTexture::Follow(const Weltall::FVram& Vram, std::span<const Weltall::FTextureRegion> Regions, std::span<const Weltall::FTexturePictureSeed> Seeds,
	std::span<const Weltall::FDrawnPicture> Pictures)
{
	SendReplacements(BoundReplacements->Follow(Vram, Regions, Seeds, Pictures));
	return Follow(Vram);
}

bool FVramTexture::FollowPictures(const Weltall::FVram& Vram, const Weltall::FDisplayTextureUses& Uses)
{
	SendReplacements(BoundReplacements->Follow(Vram, Uses));
	return Follow(Vram);
}

const Weltall::IReplacedTexels& FVramTexture::Replaced() const
{
	return *BoundReplacements;
}

void FVramTexture::SetReplacementExclusions(std::span<const Weltall::FVramRect> Rectangles)
{
	BoundReplacements->SetExclusions(Rectangles);
}

void FVramTexture::ReleaseUnusedReplacements(const Weltall::FVram& Vram)
{
	if (!TextureMods().IsActive()) SendReplacements(BoundReplacements->Follow(Vram, std::span<const Weltall::FTextureRegion>()));
}

void FVramTexture::SendReplacements(std::optional<Weltall::FTextureReplacementUploads> Uploads)
{
	if (Uploads) ReplacementGpu->Send(MoveTemp(*Uploads));
}
