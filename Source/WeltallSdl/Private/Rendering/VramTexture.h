#pragma once

#include "Display/DisplayDevice.h"
#include "Kit/Gpu/GpuResource.h"
#include "Graphics/Vram.h"
#include "Rendering/ReplacementTextures.h"
#include "Textures/TextureReplacements.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace Weltall
{
	class FTextureModLibrary;
	struct FFineGlyphs;
}

namespace Weltall::Sdl
{
	/** A finer font's glyphs (FFineGlyphs) on the GPU, for every VRAM whose text is drawn with them. */
	class FFineGlyphTexture
	{
	public:
		explicit FFineGlyphTexture(std::shared_ptr<const FFineGlyphs> InGlyphs) : Glyphs(std::move(InGlyphs)) {}

		const std::shared_ptr<const FFineGlyphs>& Font() const { return Glyphs; }
		/** Sends the glyphs, the first time. */
		void Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy);
		/** Null before they were sent, or where the GPU could not hold them. */
		SDL_GPUTexture* Texture() const { return Sheet.Get(); }

	private:
		std::shared_ptr<const FFineGlyphs> Glyphs;
		SdlKit::FGpuTexture Sheet;
		bool bUploaded = false;
	};

	/** The finer font in use, one texture for all the VRAMs that show it. */
	class FFineGlyphTextures
	{
	public:
		std::shared_ptr<FFineGlyphTexture> Of(const std::shared_ptr<const FFineGlyphs>& Glyphs);

	private:
		std::weak_ptr<FFineGlyphTexture> InUse;
	};

	/**
	 * A VRAM on the GPU, its units as the shaders fetch them (PsxVram.ush): FVram::Width x FVram::Rows of 16 bits, the port's
	 * rows after the console's, the marks of the glyphs drawn in a finer font, and the pictures of Packs that stand for its
	 * textures. What it follows is copied at once and sent when a frame draws with it.
	 */
	class FVramTexture final : public IDisplayVram
	{
	public:
		/** Whether the shaders can read a VRAM on Device (SDL_GetError says why not). */
		static bool IsSupported(SDL_GPUDevice* Device);

		FVramTexture(SDL_GPUDevice* InDevice, std::shared_ptr<FFineGlyphTextures> InFonts, FTextureModLibrary& InPacks);

		void SetUpscaled(bool bUpscaled) override;
		bool Follow(const FVram& Vram) override;
		void WriteScreen(std::span<const FDisplayScreenWrite> Written) override;
		void FollowPictures(const FVram& Vram, const FDisplayTextureUses& Uses) override;
		const IReplacedTexels& Replaced() const override { return Bound; }

		/** Whether what it followed last is still to be sent. */
		bool HasUpload() const { return bUnitsPending || bEdgesPending || bMarksPending || (Font && Font->Texture() == nullptr) || Shown.HasUpload(); }
		/** Sends what it followed last, unless it has been sent. */
		void Upload(SDL_GPUCopyPass* Copy);
		/** The screen's pixels still to be written into its units (FVramRenderer), which are its caller's from then on. */
		std::vector<FDisplayScreenWrite> TakeScreenWrites() { return std::exchange(ScreenWrites, {}); }

		/** Null where the GPU could not hold it. */
		SDL_GPUTexture* Units() const { return Texture.Get(); }

		/** The text in a finer font: its glyphs' marks, the font's sheet, and that sheet's scale, 0 with none. */
		struct FGlyphs
		{
			SDL_GPUTexture* Marks = nullptr;
			SDL_GPUTexture* Sheet = nullptr;
			uint32 Scale = 0;
		};
		FGlyphs Glyphs() const;

		/** The pictures that stand for its textures. */
		const FReplacementTextures& Replacements() const { return Shown; }

		/** The texels of its two indexed depths, upscaled; null where its scenes ask for none, or none are made yet. */
		struct FUpscaled
		{
			SDL_GPUTexture* Indexed4 = nullptr;
			SDL_GPUTexture* Indexed8 = nullptr;
		};
		FUpscaled Upscaled() const { return {Texels[0].Upscaled.Get(), Texels[1].Upscaled.Get()}; }

	private:
		/** Upscales the texels, which stay here. */
		friend class FVramRenderer;

		/** A depth's texels doubled, and doubled again. */
		struct FUpscaledTexels
		{
			SdlKit::FGpuTexture Doubled;
			SdlKit::FGpuTexture Upscaled;
		};

		/** Copies Bytes from Source into Transfer, made with room for them at first; false when it cannot. */
		bool Stage(SdlKit::FGpuTransferBuffer& Transfer, const void* Source, uint32 Bytes);

		SDL_GPUDevice* Device;
		std::shared_ptr<FFineGlyphTextures> Fonts;
		FTextureModLibrary& Packs;
		FTextureReplacements Bound;
		FReplacementTextures Shown;
		SdlKit::FGpuTexture Texture;
		SdlKit::FGpuTransferBuffer UnitsStaged;
		std::vector<FDisplayScreenWrite> ScreenWrites;
		/** Each unit's edge flags, which the upscaling reads, and what it made, 4-bit and 8-bit; the tiles changed since. */
		bool bUpscales = false;
		SdlKit::FGpuTexture Edges;
		SdlKit::FGpuTransferBuffer EdgesStaged;
		std::array<FUpscaledTexels, 2> Texels;
		FVramTiles ChangedTiles{};
		/** Made with the first text of a finer font, whose glyphs Font holds while any is there. */
		SdlKit::FGpuTexture Marks;
		SdlKit::FGpuTransferBuffer MarksStaged;
		std::shared_ptr<FFineGlyphTexture> Font;
		/** The lineage and revision of the VRAM last taken. */
		struct FTaken
		{
			uint32 Lineage = 0;
			uint32 Revision = 0;
		};
		std::optional<FTaken> Taken;
		bool bUnitsPending = false;
		bool bEdgesPending = false;
		bool bMarksPending = false;
	};
}
