#pragma once

#include "CoreMinimal.h"
#include "RenderResource.h"
#include "RHIResources.h"

#include <memory>

namespace Weltall
{
	struct FFineGlyphs;
}

/** A finer font's glyphs (Weltall::FFineGlyphs) on the GPU, one texture for every VRAM whose text is drawn with them. */
class FFineGlyphTexture final : public FRenderResource
{
public:
	/** Glyphs' texture: the one in use, or made now and let go with its last user. Game thread. */
	static TSharedRef<FFineGlyphTexture> Of(const std::shared_ptr<const Weltall::FFineGlyphs>& Glyphs);

	explicit FFineGlyphTexture(std::shared_ptr<const Weltall::FFineGlyphs> InGlyphs) : Glyphs(MoveTemp(InGlyphs)) {}

	virtual void InitRHI(FRHICommandListBase& RHICmdList) override;
	virtual void ReleaseRHI() override { Sheet.SafeRelease(); }

	FRHITexture* Texture() const { return Sheet; }
	/** The sheet's texels across one of the game's pixels. */
	uint32 Scale() const;

private:
	std::shared_ptr<const Weltall::FFineGlyphs> Glyphs;
	FTextureRHIRef Sheet;
};
