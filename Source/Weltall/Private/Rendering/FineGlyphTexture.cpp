#include "FineGlyphTexture.h"

#include "Rendering/SharedRenderResource.h"
#include "RHICommandList.h"
#include "RHITextureInitializer.h"
#include "Text/FineGlyphs.h"

TSharedRef<FFineGlyphTexture> FFineGlyphTexture::Of(const std::shared_ptr<const Weltall::FFineGlyphs>& Glyphs)
{
	check(IsInGameThread());
	// A texture in use holds its glyphs, so their address names them.
	static TMap<const Weltall::FFineGlyphs*, TWeakPtr<FFineGlyphTexture>> InUse;
	if (const TSharedPtr<FFineGlyphTexture> Found = InUse.FindRef(Glyphs.get()).Pin())
	{
		return Found.ToSharedRef();
	}
	const TSharedRef<FFineGlyphTexture> Made = ShareRenderResource(new FFineGlyphTexture(Glyphs));
	InUse.Reset();
	InUse.Add(Glyphs.get(), Made);
	return Made;
}

void FFineGlyphTexture::InitRHI(FRHICommandListBase& RHICmdList)
{
	const FRHITextureCreateDesc Desc = FRHITextureCreateDesc::Create2D(TEXT("FineGlyphs"), FIntPoint(Glyphs->Width, Glyphs->Height), PF_R8G8)
		.SetFlags(ETextureCreateFlags::ShaderResource)
		.SetInitialState(ERHIAccess::SRVMask)
		.SetInitActionInitializer();
	FRHITextureInitializer Initializer = RHICmdList.CreateTextureInitializer(Desc);
	const FRHITextureSubresourceInitializer Subresource = Initializer.GetTexture2DSubresource(0);
	const int32 RowBytes = Glyphs->Width * Weltall::FFineGlyphs::TexelBytes;
	for (int32 Row = 0; Row < Glyphs->Height; ++Row)
	{
		FMemory::Memcpy(static_cast<uint8*>(Subresource.Data) + Row * Subresource.Stride, Glyphs->Texels.data() + static_cast<std::size_t>(Row) * RowBytes, RowBytes);
	}
	Sheet = Initializer.Finalize();
}

uint32 FFineGlyphTexture::Scale() const
{
	return static_cast<uint32>(Glyphs->Scale);
}
