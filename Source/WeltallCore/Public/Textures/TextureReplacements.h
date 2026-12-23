#pragma once

#include "Graphics/TexturePictures.h"
#include "Graphics/TextureRegion.h"
#include "Graphics/Vram.h"
#include "Scene/ScenePictures.h"
#include "Textures/TextureReplacementBindings.h"
#include "Textures/TextureReplacementTables.h"

#include <optional>
#include <span>
#include <vector>

namespace Weltall
{
	class FTextureModLibrary;
	struct FDisplayTextureUses;

	/**
	 * The replacements and captures of the textures drawn from one VRAM on a frontend's GPU: which region stands for which
	 * picture (FTextureReplacementBindings) and where they lie on the GPU (FTextureReplacementTables). The game's thread's.
	 */
	class FTextureReplacements
	{
	public:
		/** Library's, for a GPU whose textures are MostTextureSize a side at most. */
		WELTALLCORE_API FTextureReplacements(FTextureModLibrary& InLibrary, int32 MostTextureSize);

		/**
		 * Binds the texture regions a frame draws, in order of precedence, to their replacements and captures (an empty set
		 * releases the previous scene's). Seeds teach replacements their colours beside the pictures VRAM holds; Pictures are
		 * those the frame draws through views of their own. What the GPU is to be sent before the frame, none when nothing
		 * changed; while the library neither replaces nor captures, what was bound is released.
		 */
		WELTALLCORE_API std::optional<FTextureReplacementUploads> Follow(const FVram& Vram, std::span<const FTextureRegion> Regions,
			std::span<const FTexturePictureSeed> Seeds = {}, std::span<const FDrawnPicture> Pictures = {});
		/**
		 * The same for all a frame draws: the mesh's pictures, the models' (their regions with the colours their loads gave
		 * them, GearTextureRegions), each sprite's cell, the panorama's strip, the pictures a sheet's frames draw (the battle
		 * HUD's, MenuSheetTextureRegions), and for anything else drawn from a view without any of them, the pictures VRAM
		 * holds in it (FVram::Pictures) or else its whole page; and the pictures it draws through views of their own
		 * (FFieldSceneDraw::Pictures).
		 */
		WELTALLCORE_API std::optional<FTextureReplacementUploads> Follow(const FVram& Vram, const FDisplayTextureUses& Uses);
		/** Regions written from rendered pictures rather than CPU VRAM cannot identify a disc texture. */
		WELTALLCORE_API void SetExclusions(std::span<const FVramRect> Rectangles);

	private:
		/** Whether the units of Region's picture, or unless bOwnColors its CLUT, overlap a region written from rendered pictures. */
		bool IsExcluded(const FTextureRegion& Region, bool bOwnColors) const;

		FTextureModLibrary& Library;
		FTextureReplacementBindings Bindings;
		FTextureReplacementTables Tables;
		std::vector<FVramRect> Exclusions;
		bool bBound = false;

		/** A frame's uses while they are gathered, kept for their memory. */
		std::vector<FTextureRegion> Regions;
		std::vector<FTextureRegion> InPictures;
		std::vector<uint32> Pages;
		std::vector<uint32> RegionViews;
		std::vector<FDrawnPicture> Pictures;
	};
}
