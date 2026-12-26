#include "Textures/TextureReplacements.h"

#include "Display/DisplayDevice.h"
#include "Presentation/DrawList.h"
#include "Scene/FieldSceneDraw.h"
#include "Textures/PictureKinds.h"
#include "Textures/TextureModLibrary.h"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace Weltall
{
	namespace
	{
		bool OverlapsWrapped(int32 StartA, int32 LengthA, int32 StartB, int32 LengthB, int32 Limit)
		{
			if (LengthA <= 0 || LengthB <= 0)
			{
				return false;
			}
			StartA &= Limit - 1;
			StartB &= Limit - 1;
			LengthA = std::min(LengthA, Limit);
			LengthB = std::min(LengthB, Limit);
			const auto Overlap = [](int32 LowA, int32 HighA, int32 LowB, int32 HighB) { return LowA < HighB && LowB < HighA; };
			return Overlap(StartA, StartA + LengthA, StartB, StartB + LengthB) || Overlap(StartA + Limit, StartA + LengthA + Limit, StartB, StartB + LengthB) ||
				Overlap(StartA, StartA + LengthA, StartB + Limit, StartB + LengthB + Limit);
		}

		bool OverlapsWritten(const FVramRect& Source, const FVramRect& Written)
		{
			return Source.Y < FVram::Height && OverlapsWrapped(Source.X, Source.Width, Written.X, Written.Width, FVram::Width) &&
				OverlapsWrapped(Source.Y, Source.Height, Written.Y, Written.Height, FVram::Height);
		}

		/** The number of the last set of pictures bound to any VRAM. */
		std::atomic<uint64> LastSet = 0;

		template <typename T, typename TRange>
		void Append(std::vector<T>& To, const TRange& From)
		{
			To.insert(To.end(), From.begin(), From.end());
		}
	}

	FTextureReplacements::FTextureReplacements(FTextureModLibrary& InLibrary, int32 MostTextureSize)
		: Library(InLibrary), Bindings(InLibrary), Tables(MostTextureSize, InLibrary.AtlasOfSurfaces(), InLibrary.Report())
	{
	}

	void FTextureReplacements::SetExclusions(std::span<const FVramRect> Rectangles)
	{
		Exclusions.assign(Rectangles.begin(), Rectangles.end());
	}

	bool FTextureReplacements::IsExcluded(const FTextureRegion& Region, bool bOwnColors) const
	{
		if (Exclusions.empty())
		{
			return false;
		}
		const FTexturePage Page = TextureViewPage(Region.View);
		const FClutPosition Clut = TextureViewClut(Region.View);
		const FVramRect Texels = TextureRegionUnits(Region);
		const FVramRect Colors{static_cast<int16>(Clut.X), static_cast<int16>(Clut.Y), static_cast<int16>(Page.Depth == ETextureDepth::Indexed4 ? 16 : 256), 1};
		const bool bClut = !bOwnColors && Page.Depth != ETextureDepth::Direct15;
		return std::ranges::any_of(Exclusions, [&](const FVramRect& Written) { return OverlapsWritten(Texels, Written) || (bClut && OverlapsWritten(Colors, Written)); });
	}

	std::optional<FTextureReplacementUploads> FTextureReplacements::Follow(const FVram& Vram, std::span<const FTextureRegion> DrawnRegions,
		std::span<const FTexturePictureSeed> Seeds, std::span<const FDrawnPicture> DrawnPictures)
	{
		if (!Library.IsActive())
		{
			if (!bBound)
			{
				return std::nullopt;
			}
			bBound = false;
			Bindings.Reset();
			FTextureReplacementUploads Released = Tables.Update({});
			KeepShown();
			return Released;
		}
		const bool bChanged = Bindings.Follow(Vram, DrawnRegions, Seeds, DrawnPictures,
			[this](const FTextureRegion& Region, bool bOwnColors) { return IsExcluded(Region, bOwnColors); });
		bBound = !Bindings.Bound().empty();
		if (!bChanged)
		{
			return std::nullopt;
		}
		FTextureReplacementUploads Uploads = Tables.Update(Bindings.Bound());
		KeepShown();
		return Uploads;
	}

	void FTextureReplacements::KeepShown()
	{
		for (const FBoundTextureRegion& Bound : Bindings.Bound())
		{
			if (!FDrawnPicture::IsView(Bound.Region.View) && Tables.Holds(*Bound.Image))
			{
				NextShown.push_back({Bound.Region, Bound.Image});
			}
		}
		std::ranges::stable_sort(NextShown, {}, [](const FShownRegion& Entry) { return Entry.Region.View; });
		if (NextShown != Shown)
		{
			std::swap(Shown, NextShown);
			BoundSet = Shown.empty() ? 0 : ++LastSet;
		}
		NextShown.clear();
	}

	uint8 FTextureReplacements::KindsWithin(uint32 View, const FTexelRect& Rect, bool bFiltered, uint8 Original) const
	{
		uint8 Kinds = 0;
		const auto OfView = std::ranges::equal_range(Shown, View, {}, [](const FShownRegion& Entry) { return Entry.Region.View; });
		for (const FShownRegion& Entry : OfView)
		{
			const FTextureRegion& Region = Entry.Region;
			const int32 FirstU = std::max<int32>(Rect.FirstU, Region.U);
			const int32 FirstV = std::max<int32>(Rect.FirstV, Region.V);
			const int32 LastU = std::min<int32>(Rect.LastU, Region.U + Region.Width - 1);
			const int32 LastV = std::min<int32>(Rect.LastV, Region.V + Region.Height - 1);
			if (FirstU > LastU || FirstV > LastV)
			{
				continue;
			}
			// A pixel of the picture lies over a texel of its own where a texel is a whole number of them; blended, those beside it count too.
			const FTextureModImage& Image = *Entry.Image;
			const bool bOwnTexels = !bFiltered && Image.Width % Region.PictureTexelsWide() == 0 && Image.Height % Region.PictureTexelsHigh() == 0;
			const float ScaleU = static_cast<float>(Image.Width) / static_cast<float>(Region.PictureTexelsWide());
			const float ScaleV = static_cast<float>(Image.Height) / static_cast<float>(Region.PictureTexelsHigh());
			const int32 Beside = bFiltered ? 1 : 0;
			Kinds |= PictureKindsWithin(Image, static_cast<int32>(std::floor(static_cast<float>(FirstU - Region.PictureFirstU()) * ScaleU)) - Beside,
				static_cast<int32>(std::floor(static_cast<float>(FirstV - Region.PictureFirstV()) * ScaleV)) - Beside,
				static_cast<int32>(std::ceil(static_cast<float>(LastU + 1 - Region.PictureFirstU()) * ScaleU)) - 1 + Beside,
				static_cast<int32>(std::ceil(static_cast<float>(LastV + 1 - Region.PictureFirstV()) * ScaleV)) - 1 + Beside, bOwnTexels ? Original : TexelKinds::Any);
			if (Region.Contains(Rect.FirstU, Rect.FirstV) && Region.Contains(Rect.LastU, Rect.LastV))
			{
				return Kinds;
			}
		}
		return Kinds | Original;
	}

	std::optional<FTextureReplacementUploads> FTextureReplacements::Follow(const FVram& Vram, const FDisplayTextureUses& Uses)
	{
		if (!Library.IsActive())
		{
			return Follow(Vram, std::span<const FTextureRegion>());
		}
		Regions.clear();
		Pictures.clear();
		RegionViews.clear();
		Pages.clear();
		if (Uses.Mesh != nullptr)
		{
			Append(Regions, Uses.Mesh->TextureRegions());
			Append(Pictures, Uses.Mesh->Pictures());
		}
		for (const FTexturePictureSeed& Model : Uses.Models)
		{
			Regions.push_back(Model.Region);
		}
		Append(Regions, Uses.Sheets);
		for (const FFieldSceneDraw* Draw : Uses.Scenes)
		{
			if (Draw != nullptr)
			{
				Append(Regions, Draw->SpriteCells);
				Append(Regions, Draw->BackdropRegions);
				Append(Pictures, Draw->Pictures);
			}
		}
		for (const FFieldSceneDraw* Draw : Uses.Scenes)
		{
			if (Draw == nullptr)
			{
				continue;
			}
			for (const FFieldScenePolygonState& State : Draw->DynamicPolygons)
			{
				if (State.Texture == NoTextureView || FDrawnPicture::IsView(State.Texture))
				{
					continue;
				}
				if ((State.Flags & FieldPolygonFlags::Sprite) == 0 || (State.Flags & FieldPolygonFlags::Window) != 0)
				{
					Pages.push_back(State.Texture);
					continue;
				}
				// A sprite's or particle's quad reads exactly its cell, unless it is some rows of a cell already taken whole.
				const FTextureRegion Quad = TextureRegionBetween(State.Texture, static_cast<uint8>(State.TexelMin), static_cast<uint8>(State.TexelMin >> 8),
					static_cast<uint8>(State.TexelMax), static_cast<uint8>(State.TexelMax >> 8));
				const bool bInCell = std::ranges::any_of(Draw->SpriteCells, [&Quad](const FTextureRegion& Cell)
				{
					return Cell.View == Quad.View && Cell.Contains(Quad.U, Quad.V) && Cell.Contains(Quad.U + Quad.Width - 1, Quad.V + Quad.Height - 1);
				});
				if (!bInCell)
				{
					Regions.push_back(Quad);
				}
			}
		}
		for (const FDrawList* List : Uses.Lists)
		{
			if (List == nullptr)
			{
				continue;
			}
			for (const auto& Primitive : List->Primitives)
			{
				if (Primitive.Texture)
				{
					Pages.push_back(PackTextureView(Primitive.Texture->Page, Primitive.Texture->Clut));
				}
			}
		}
		// Whatever else is drawn from a view no region is known on takes the pictures VRAM holds there, or else its whole page as one.
		for (const FTextureRegion& Region : Regions)
		{
			RegionViews.push_back(Region.View);
		}
		std::ranges::sort(RegionViews);
		std::ranges::sort(Pages);
		Pages.erase(std::unique(Pages.begin(), Pages.end()), Pages.end());
		for (const uint32 Page : Pages)
		{
			if (std::ranges::binary_search(RegionViews, Page))
			{
				continue;
			}
			InPictures.clear();
			AddPictureRegionsInView(Vram.Pictures(), Page, InPictures);
			if (InPictures.empty())
			{
				Regions.push_back(WholeTextureView(Page));
			}
			else
			{
				Append(Regions, InPictures);
			}
		}
		// A whole page holds what the game draws through other CLUTs too, such as the menus' text beside the save icons: a pack's
		// pictures cover only their own uploads in it, as in Beetle, each a region of its own after the page's (which Weltall's
		// own picture of the page, where it has one, comes before).
		for (std::size_t Index = 0, Count = Regions.size(); Index < Count; ++Index)
		{
			const FTextureRegion Whole = Regions[Index];
			if (Whole == WholeTextureView(Whole.View))
			{
				Library.AddPackedPartRegions(Vram, Whole, Regions);
			}
		}
		std::optional<FTextureReplacementUploads> Uploads = Follow(Vram, Regions, Uses.Models, Pictures);
		// The bindings hold the pictures now.
		Pictures.clear();
		return Uploads;
	}
}
