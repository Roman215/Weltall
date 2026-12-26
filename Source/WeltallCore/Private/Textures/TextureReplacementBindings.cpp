#include "Textures/TextureReplacementBindings.h"

#include "Foundation/AssetKey.h"
#include "Textures/TextureModLibrary.h"

#include <algorithm>
#include <utility>

namespace Weltall
{
	namespace
	{
		/** Bindings kept for regions no frame has drawn lately, past which the oldest are let go. */
		constexpr std::size_t KeptBindings = 16384;
		constexpr uint64 RecentFrames = 600;

		std::shared_ptr<const std::vector<uint16>> PaletteOf(std::span<const uint16> Colors)
		{
			return std::make_shared<const std::vector<uint16>>(Colors.begin(), Colors.end());
		}

		std::shared_ptr<const std::vector<uint16>> ReadPalette(const FVram& Vram, uint32 View)
		{
			std::array<uint16, 256> Colors{};
			const std::span<const uint16> Clut = ReadTextureViewClut(Vram, View, Colors);
			return Clut.empty() ? nullptr : PaletteOf(Clut);
		}
	}

	std::size_t FTextureReplacementBindings::FHashRegionId::operator()(const FRegionId& Id) const
	{
		uint64 Hash = static_cast<uint64>(Id.Lineage) << 32 | Id.Region.View;
		Hash = (Hash ^ (Hash >> 29)) * 0xBF58476D1CE4E5B9ULL;
		Hash ^= static_cast<uint64>(Id.Region.U) | static_cast<uint64>(Id.Region.V) << 8 | static_cast<uint64>(Id.Region.Width) << 16 | static_cast<uint64>(Id.Region.Height) << 32;
		Hash = (Hash ^ (Hash >> 32)) * 0x94D049BB133111EBULL;
		return static_cast<std::size_t>(Hash ^ (Hash >> 31));
	}

	bool FTextureReplacementBindings::Follow(const FVram& Vram, std::span<const FTextureRegion> Regions, std::span<const FTexturePictureSeed> ModelSeeds,
		std::span<const FDrawnPicture> DrawnPictures, const FIsExcluded& IsExcluded)
	{
		if (Generation != Library.Generation())
		{
			Generation = Library.Generation();
			Bindings.clear();
			Pictures.clear();
			Learned.clear();
			++LearnedRevision;
		}
		++Frame;
		Next.clear();
		Library.CollectDecodes();
		const uint64 Started = Library.DecodesStarted();
		const uint64 Taught = LearnedRevision;
		const bool bCapturing = Library.IsCapturing();
		FollowPictures(Vram, ModelSeeds, bCapturing, IsExcluded);
		Drawn.clear();
		for (const FTextureRegion& Region : Regions)
		{
			if (Region.Width == 0 || Region.Height == 0 || IsExcluded(Region, false))
			{
				continue;
			}
			FBindings::value_type& Entry = *Bindings.try_emplace(FRegionId{Vram.Lineage(), Region}).first;
			Drawn.push_back(&Entry);
			FBinding& Binding = Entry.second;
			const bool bUntouched = Binding.bRead && Binding.VramRevision == Vram.Revision();
			const uint32 Units = bUntouched ? Binding.UnitsRevision : TextureRegionRevision(Vram, Region);
			const uint32 Clut = bUntouched ? Binding.ClutRevision : TextureViewClutRevision(Vram, Region.View);
			Binding.VramRevision = Vram.Revision();
			const bool bSteady = Binding.bRead && Binding.UnitsRevision == Units;
			if (!bSteady)
			{
				Binding.Texels = ReadTextureRegionTexels(Vram, Region);
				Binding.Key = TextureRegionKey(Vram, Region, Binding.Texels);
				Binding.UnitsRevision = Units;
				Binding.ClutRevision = Clut;
				Binding.bRead = true;
				Binding.bCapturePending = bCapturing;
				Bind(Binding, Vram, Region, false);
			}
			else if (Binding.ClutRevision != Clut)
			{
				Binding.ClutRevision = Clut;
				const uint64 Key = TextureRegionKey(Vram, Region, Binding.Texels);
				if (Key != Binding.Key)
				{
					Binding.Key = Key;
					Bind(Binding, Vram, Region, true);
				}
			}
			else if (Binding.bPending || (!Binding.Image && Binding.LearnedSeen != LearnedRevision))
			{
				Bind(Binding, Vram, Region, true);
			}
			// Captured once its texels have held still for a frame: a picture the game animates by moving texels has none to save.
			if (bSteady && Binding.bCapturePending && (!Library.NeedsCapture(Binding.Key) || Library.HasCaptureRoom()))
			{
				Binding.bCapturePending = false;
				if (Library.NeedsCapture(Binding.Key))
				{
					Library.Capture(Binding.Key, DecodeTextureRegion(Vram, Region));
				}
			}
			Binding.LastFrame = Frame;
		}
		// Pictures asked for this frame that arrive within the wait are drawn this frame, and what this frame taught is
		// learned in it: the pictures VRAM holds and the regions that asked teach first, then the regions of the same indices.
		const bool bAsked = Library.DecodesStarted() != Started;
		if (bAsked)
		{
			Library.WaitForDecodes();
			RetryPictures();
		}
		if (bAsked || LearnedRevision != Taught)
		{
			for (const bool bLearning : {false, true})
			{
				for (FBindings::value_type* const Entry : Drawn)
				{
					FBinding& Binding = Entry->second;
					if (bLearning ? !Binding.Image && Binding.LearnedSeen != LearnedRevision : bAsked && Binding.bPending)
					{
						Bind(Binding, Vram, Entry->first.Region, true);
					}
				}
			}
		}
		// First: a polygon drawn from a picture of its own has nothing else to show, should the GPU's room run out.
		for (const FDrawnPicture& Picture : DrawnPictures)
		{
			Next.push_back({Picture.Region, Picture.Image, nullptr});
		}
		for (FBindings::value_type* const Entry : Drawn)
		{
			if (Entry->second.Image)
			{
				Next.push_back({Entry->first.Region, Entry->second.Image, Entry->second.Palette, FollowsColors(Entry->second, Vram, Entry->first.Region.View)});
			}
		}
		Drawn.clear();
		if (Bindings.size() + Pictures.size() > KeptBindings)
		{
			Forget();
		}
		if (Next == Current)
		{
			return false;
		}
		std::swap(Next, Current);
		return true;
	}

	void FTextureReplacementBindings::Bind(FBinding& Binding, const FVram& Vram, const FTextureRegion& Region, bool bKeepOnMiss)
	{
		Binding.LearnedSeen = LearnedRevision;
		const uint64 Indices = AssetKeyOfDigest(Binding.Texels.Digest);
		// A whole page holds pictures the game draws through different CLUTs, so its indices say nothing of what another CLUT
		// shows: it neither teaches nor learns, and a pack's pictures in it are regions of their own (FTextureReplacements).
		const bool bWholePage = Region == WholeTextureView(Region.View);
		FTextureModLookup Lookup = Library.Find(Binding.Key, Region.PictureTexelsWide(), Region.PictureTexelsHigh(), MaxPixels);
		if (!Lookup.Image && !Lookup.bPending && !bWholePage)
		{
			Lookup = Library.FindPacked(Vram, Region, Binding.Key, MaxPixels);
		}
		Binding.bPending = Lookup.bPending;
		if (Lookup.Image)
		{
			Binding.Image = std::move(Lookup.Image);
			Binding.Palette = ReadPalette(Vram, Region.View);
			// The same indices drawn through another CLUT (a fog level, a colour variant) take this picture, following their colours from these.
			if (Binding.Palette && !bWholePage)
			{
				Teach(Indices, Binding.Image, Binding.Palette);
			}
			return;
		}
		if (!bWholePage && !ReadTextureViewClut(Vram, Region.View, Colors).empty())
		{
			if (const auto Taught = Learned.find(Indices); Taught != Learned.end())
			{
				Binding.Image = Taught->second.Image;
				Binding.Palette = Taught->second.Palette;
				return;
			}
		}
		if (!bKeepOnMiss)
		{
			Binding.Image.reset();
			Binding.Palette.reset();
		}
	}

	bool FTextureReplacementBindings::FollowsColors(FBinding& Binding, const FVram& Vram, uint32 View)
	{
		if (Binding.Compared != Binding.Palette.get())
		{
			Binding.Compared = Binding.Palette.get();
			Binding.bFollowsColors = false;
		}
		else if (Binding.ComparedRevision == Binding.ClutRevision)
		{
			return Binding.bFollowsColors;
		}
		Binding.ComparedRevision = Binding.ClutRevision;
		// Colours that have moved once mostly move on and back: then it stays.
		if (Binding.Palette && !Binding.bFollowsColors)
		{
			const auto Color = [](uint16 Unit) { return Unit & 0x7FFF; };
			Binding.bFollowsColors = !std::ranges::equal(ReadTextureViewClut(Vram, View, Colors), *Binding.Palette, {}, Color, Color);
		}
		return Binding.bFollowsColors;
	}

	void FTextureReplacementBindings::Teach(uint64 Indices, const std::shared_ptr<const FTextureModImage>& Image, const std::shared_ptr<const std::vector<uint16>>& Palette)
	{
		FLearned& Taught = Learned[Indices];
		if (Taught.Image != Image || Taught.Palette != Palette)
		{
			Taught = {Image, Palette};
			++LearnedRevision;
		}
	}

	void FTextureReplacementBindings::FollowPictures(const FVram& Vram, std::span<const FTexturePictureSeed> ModelSeeds, bool bCapturing, const FIsExcluded& IsExcluded)
	{
		if (SeedsLineage != Vram.Lineage() || SeedsRevision != Vram.Revision())
		{
			SeedsLineage = Vram.Lineage();
			SeedsRevision = Vram.Revision();
			Seeds.clear();
			AddPictureSeeds(Vram.Pictures(), Seeds);
		}
		for (const std::span<const FTexturePictureSeed> Taught : {std::span<const FTexturePictureSeed>(Seeds), ModelSeeds})
		{
			for (const FTexturePictureSeed& Seed : Taught)
			{
				FollowPicture(Vram, Seed, bCapturing, IsExcluded);
			}
		}
	}

	void FTextureReplacementBindings::FollowPicture(const FVram& Vram, const FTexturePictureSeed& Seed, bool bCapturing, const FIsExcluded& IsExcluded)
	{
		const bool bIndexed = TextureViewPage(Seed.Region.View).Depth != ETextureDepth::Direct15;
		// An indexed picture that came without colours has none to teach or be saved in; its own colours lie nowhere in VRAM to be written over.
		if ((bIndexed && !Seed.Palette) || IsExcluded(Seed.Region, true))
		{
			return;
		}
		FBinding& Picture = Pictures[{Vram.Lineage(), Seed.Region}];
		const bool bUntouched = Picture.bRead && Picture.VramRevision == Vram.Revision();
		const uint32 Units = bUntouched ? Picture.UnitsRevision : TextureRegionRevision(Vram, Seed.Region);
		Picture.VramRevision = Vram.Revision();
		const std::span<const uint16> Own = Seed.Palette ? std::span<const uint16>(*Seed.Palette) : std::span<const uint16>();
		const bool bSteady = Picture.bRead && Picture.UnitsRevision == Units;
		if (!bSteady)
		{
			Picture.Texels = ReadTextureRegionTexels(Vram, Seed.Region);
			Picture.Key = TextureRegionKeyWith(Picture.Texels, Own);
			Picture.Named = Seed.Key != 0 ? Seed.Key : Picture.Key;
			Picture.UnitsRevision = Units;
			Picture.bRead = true;
			Picture.bCapturePending = bCapturing;
			Picture.Palette = bIndexed ? PaletteOf(Own) : nullptr;
			Picture.Image.reset();
			FindPicture(Picture, Seed.Region);
		}
		else if (Seed.Key != 0 && Seed.Key != Picture.Named)
		{
			// Another model's picture on the same texels.
			Picture.Named = Seed.Key;
			Picture.Image.reset();
			FindPicture(Picture, Seed.Region);
		}
		else if (Picture.bPending)
		{
			FindPicture(Picture, Seed.Region);
		}
		if (bSteady && Picture.bCapturePending && (!Library.NeedsCapture(Picture.Key) || Library.HasCaptureRoom()))
		{
			Picture.bCapturePending = false;
			if (Library.NeedsCapture(Picture.Key))
			{
				Library.Capture(Picture.Key, DecodeTextureRegionWith(Vram, Seed.Region, Own));
			}
		}
		Picture.LastFrame = Frame;
	}

	void FTextureReplacementBindings::FindPicture(FBinding& Picture, const FTextureRegion& Region)
	{
		FTextureModLookup Lookup = Library.Find(Picture.Named, Region.PictureTexelsWide(), Region.PictureTexelsHigh(), MaxPixels);
		Picture.bPending = Lookup.bPending;
		if (!Lookup.Image)
		{
			return;
		}
		Picture.Image = std::move(Lookup.Image);
		if (Picture.Palette)
		{
			Teach(AssetKeyOfDigest(Picture.Texels.Digest), Picture.Image, Picture.Palette);
		}
	}

	void FTextureReplacementBindings::RetryPictures()
	{
		for (auto& [Id, Picture] : Pictures)
		{
			if (Picture.bPending && Picture.LastFrame == Frame)
			{
				FindPicture(Picture, Id.Region);
			}
		}
	}

	void FTextureReplacementBindings::Forget()
	{
		for (FBindings* Kept : {&Bindings, &Pictures})
		{
			std::erase_if(*Kept, [this](const FBindings::value_type& Entry) { return Entry.second.LastFrame + RecentFrames < Frame; });
		}
	}

	void FTextureReplacementBindings::Reset()
	{
		Bindings.clear();
		Pictures.clear();
		Seeds.clear();
		SeedsLineage = 0;
		Learned.clear();
		++LearnedRevision;
		Current.clear();
		Next.clear();
	}
}
