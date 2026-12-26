#include "Rendering/GameDisplayDevice.h"

#include "DisplayPictures.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Rendering/FieldScreenUnitsRendering.h"
#include "Rendering/MovieRendering.h"
#include "Rendering/SharedRenderResource.h"
#include "Rendering/TextureMods.h"
#include "Rendering/VramTexture.h"

FDisplayVram::FDisplayVram() : Texture(ShareRenderResource(new FVramTexture()))
{
}

void FDisplayVram::SetUpscaled(bool bUpscaled)
{
	Texture->SetUpscaled(bUpscaled);
}

bool FDisplayVram::Follow(const Weltall::FVram& Vram)
{
	return Texture->Follow(Vram);
}

void FDisplayVram::WriteScreen(std::span<const Weltall::FDisplayScreenWrite> Written)
{
	std::vector<Weltall::FVramRect> Exclusions;
	for (const Weltall::FDisplayScreenWrite& Write : Written)
	{
		Exclusions.push_back(Write.Region.Rect);
	}
	Texture->SetReplacementExclusions(Exclusions);
	if (Written.empty())
	{
		return;
	}
	// Queued behind VRAM's last sending.
	ENQUEUE_RENDER_COMMAND(WriteScreenIntoVram)([Vram = Texture, Writes = std::vector<Weltall::FDisplayScreenWrite>(Written.begin(), Written.end())](FRHICommandListImmediate& RHICmdList)
	{
		FRDGBuilder GraphBuilder(RHICmdList);
		FRDGTextureRef Units = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Vram->Texture(), TEXT("PlayStationVram")));
		for (const Weltall::FDisplayScreenWrite& Write : Writes)
		{
			const Weltall::FFieldScreenInVram& Region = Write.Region;
			const FIntPoint Corner(Region.Rect.X, Region.Rect.Y);
			FFieldScreenUnits Into;
			Into.Rect = FIntRect(Corner, Corner + FIntPoint(Region.Rect.Width, Region.Rect.Height));
			Into.ScreenOffset = FIntPoint(Region.ScreenX, Region.ScreenY);
			Into.Brightness = Region.Brightness;
			AddFieldScreenUnitsPass(GraphBuilder, Write.Picture ? PictureTexturesOf(*Write.Picture).OfScreen(GraphBuilder) : nullptr, Units, Into);
		}
		GraphBuilder.SetTextureAccessFinal(Units, ERHIAccess::SRVMask);
		GraphBuilder.Execute();
	});
}

void FDisplayVram::FollowPictures(const Weltall::FVram& Vram, const Weltall::FDisplayTextureUses& Uses)
{
	Texture->FollowPictures(Vram, Uses);
}

const Weltall::IReplacedTexels& FDisplayVram::Replaced() const
{
	return Texture->Replaced();
}

std::shared_ptr<Weltall::IDisplayVram> FGameDisplayDevice::MakeVram()
{
	return std::make_shared<FDisplayVram>();
}

std::shared_ptr<Weltall::IDisplayMovieLine> FGameDisplayDevice::MakeMovieLine(const Weltall::FMovieSubtitlePicture& Line, int32 Width, int32 Height)
{
	return std::make_shared<FDisplayMovieLine>(ShareRenderResource(new FMovieSubtitleTexture(Line, FIntPoint(Width, Height))));
}

std::shared_ptr<Weltall::IDisplayMoviePicture> FGameDisplayDevice::MakeMoviePicture(const std::shared_ptr<const Weltall::FMdecPicture>& Picture,
	Weltall::EMovieFilter Filter, std::shared_ptr<Weltall::IDisplayMovieLine> Line)
{
	const TSharedPtr<FMovieSubtitleTexture> LineTexture = Line ? static_cast<const FDisplayMovieLine&>(*Line).Texture.ToSharedPtr() : nullptr;
	return std::make_shared<FDisplayMoviePicture>(ShareRenderResource(new FMoviePictureTexture(*Picture, Filter, LineTexture)));
}

std::shared_ptr<const Weltall::IDisplaySceneMesh> FGameDisplayDevice::MakeSceneMesh(Weltall::FFieldSceneMesh Mesh)
{
	return std::make_shared<FDisplaySceneMesh>(MoveTemp(Mesh));
}

std::shared_ptr<Weltall::IDisplayPicture> FGameDisplayDevice::MakePicture(Weltall::FDisplayFrame Shown)
{
	return FDisplayPictureTextures::Make(MoveTemp(Shown));
}

std::shared_ptr<Weltall::IDisplayBuffers> FGameDisplayDevice::MakeBuffers()
{
	return std::make_shared<FDisplayPictureBuffers>();
}

Weltall::IScenePictures* FGameDisplayDevice::Packs()
{
	return TextureMods().IsReplacing() ? &TextureMods() : nullptr;
}
