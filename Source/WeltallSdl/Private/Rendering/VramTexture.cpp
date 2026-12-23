#include "Rendering/VramTexture.h"

#include "Kit/Gpu/GpuTextures.h"
#include "Text/FineGlyphs.h"
#include "Textures/TextureModLibrary.h"

#include <SDL3/SDL_error.h>

#include <cstring>
#include <utility>

namespace Weltall::Sdl
{
	namespace
	{
		/** The screen's pixels are drawn into the units (FVramRenderer). */
		constexpr SDL_GPUTextureUsageFlags DrawnUsage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
	}

	void FFineGlyphTexture::Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy)
	{
		if (!std::exchange(bUploaded, true))
		{
			Sheet = SdlKit::MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R8G8_UNORM, Glyphs->Width, Glyphs->Height, std::as_bytes(std::span(Glyphs->Texels)));
		}
	}

	std::shared_ptr<FFineGlyphTexture> FFineGlyphTextures::Of(const std::shared_ptr<const FFineGlyphs>& Glyphs)
	{
		std::shared_ptr<FFineGlyphTexture> Found = InUse.lock();
		if (!Found || Found->Font() != Glyphs)
		{
			Found = std::make_shared<FFineGlyphTexture>(Glyphs);
			InUse = Found;
		}
		return Found;
	}

	bool FVramTexture::IsSupported(SDL_GPUDevice* Device)
	{
		return (SDL_GPUTextureSupportsFormat(Device, SDL_GPU_TEXTUREFORMAT_R16_UINT, SDL_GPU_TEXTURETYPE_2D, DrawnUsage)
				   && SDL_GPUTextureSupportsFormat(Device, SDL_GPU_TEXTUREFORMAT_R8_UINT, SDL_GPU_TEXTURETYPE_2D, DrawnUsage))
			|| SDL_SetError("The GPU cannot draw into and sample integer textures");
	}

	FVramTexture::FVramTexture(SDL_GPUDevice* InDevice, std::shared_ptr<FFineGlyphTextures> InFonts, FTextureModLibrary& InPacks)
		: Device(InDevice), Fonts(std::move(InFonts)), Packs(InPacks), Bound(InPacks, SdlKit::MostTextureSize),
		  Texture(SdlKit::MakeTexture(InDevice, SDL_GPU_TEXTUREFORMAT_R16_UINT, FVram::Width, FVram::Rows, DrawnUsage))
	{
	}

	void FVramTexture::SetUpscaled(bool bUpscaled)
	{
		if (bUpscales == bUpscaled)
		{
			return;
		}
		bUpscales = bUpscaled;
		// The units are followed again with their edges.
		Taken.reset();
		if (!bUpscaled)
		{
			bEdgesPending = false;
			Edges.Reset();
			Texels = {};
		}
	}

	bool FVramTexture::Stage(SdlKit::FGpuTransferBuffer& Transfer, const void* Source, uint32 Bytes)
	{
		if (!Transfer)
		{
			SDL_GPUTransferBufferCreateInfo Info{};
			Info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
			Info.size = Bytes;
			Transfer = SdlKit::FGpuTransferBuffer(Device, SDL_CreateGPUTransferBuffer(Device, &Info));
		}
		// Cycling gives the copy a buffer of its own while an earlier frame's upload may still read the last.
		void* Mapped = Transfer ? SDL_MapGPUTransferBuffer(Device, Transfer.Get(), true) : nullptr;
		if (Mapped == nullptr)
		{
			return false;
		}
		std::memcpy(Mapped, Source, Bytes);
		SDL_UnmapGPUTransferBuffer(Device, Transfer.Get());
		return true;
	}

	bool FVramTexture::Follow(const FVram& Vram)
	{
		if (!Packs.IsActive())
		{
			// What was bound while the packs showed is let go.
			FollowPictures(Vram, {});
		}
		if (Taken && Taken->Lineage == Vram.Lineage() && Taken->Revision == Vram.Revision())
		{
			return false;
		}
		if (bUpscales)
		{
			const FVramTiles Changed = Taken && Taken->Lineage == Vram.Lineage() && Vram.Revision() >= Taken->Revision ? Vram.TilesChangedSince(Taken->Revision)
				: FVram::EveryTile();
			for (std::size_t Row = 0; Row < ChangedTiles.size(); ++Row)
			{
				ChangedTiles[Row] |= Changed[Row];
			}
			const std::span<const uint8> UnitEdges = Vram.AllEdges();
			bEdgesPending |= Stage(EdgesStaged, UnitEdges.data(), static_cast<uint32>(UnitEdges.size_bytes()));
		}
		Taken = FTaken{Vram.Lineage(), Vram.Revision()};
		const std::span<const uint16> Units = Vram.AllUnits();
		bUnitsPending |= Stage(UnitsStaged, Units.data(), static_cast<uint32>(Units.size_bytes()));
		// They are written over whatever the last units were still to be given.
		ScreenWrites.clear();
		const std::span<const uint32> GlyphMarks = Vram.GlyphMarks();
		Font.reset();
		if (!GlyphMarks.empty())
		{
			bMarksPending |= Stage(MarksStaged, GlyphMarks.data(), static_cast<uint32>(GlyphMarks.size_bytes()));
			Font = Fonts->Of(Vram.GlyphFont());
		}
		return true;
	}

	void FVramTexture::FollowPictures(const FVram& Vram, const FDisplayTextureUses& Uses)
	{
		if (auto Changed = Bound.Follow(Vram, Uses))
		{
			Shown.Take(std::move(*Changed));
		}
	}

	void FVramTexture::WriteScreen(std::span<const FDisplayScreenWrite> Written)
	{
		std::vector<FVramRect> Rectangles;
		for (const FDisplayScreenWrite& Write : Written)
		{
			Rectangles.push_back(Write.Region.Rect);
		}
		Bound.SetExclusions(Rectangles);
		ScreenWrites.insert(ScreenWrites.end(), Written.begin(), Written.end());
	}

	void FVramTexture::Upload(SDL_GPUCopyPass* Copy)
	{
		if (std::exchange(bUnitsPending, false) && Texture)
		{
			SdlKit::CopyToTexture(Copy, UnitsStaged.Get(), Texture.Get(), FVram::Width, FVram::Rows);
		}
		if (std::exchange(bEdgesPending, false))
		{
			if (!Edges)
			{
				Edges = SdlKit::MakeTexture(Device, SDL_GPU_TEXTUREFORMAT_R8_UINT, FVram::Width, FVram::Rows, SDL_GPU_TEXTUREUSAGE_SAMPLER);
			}
			if (Edges)
			{
				SdlKit::CopyToTexture(Copy, EdgesStaged.Get(), Edges.Get(), FVram::Width, FVram::Rows);
			}
		}
		if (std::exchange(bMarksPending, false))
		{
			if (!Marks)
			{
				Marks = SdlKit::MakeTexture(Device, SDL_GPU_TEXTUREFORMAT_R32_UINT, FVram::Width, FVram::Height, SDL_GPU_TEXTUREUSAGE_SAMPLER);
			}
			if (Marks)
			{
				SdlKit::CopyToTexture(Copy, MarksStaged.Get(), Marks.Get(), FVram::Width, FVram::Height);
			}
		}
		if (Font)
		{
			Font->Upload(Device, Copy);
		}
		Shown.Upload(Device, Copy);
	}

	FVramTexture::FGlyphs FVramTexture::Glyphs() const
	{
		return Font && Marks && Font->Texture() != nullptr ? FGlyphs{Marks.Get(), Font->Texture(), static_cast<uint32>(Font->Font()->Scale)} : FGlyphs{};
	}
}
