#include "Textures/SpriteFramePacks.h"

#include "Foundation/AssetKey.h"
#include "Foundation/Sha1.h"
#include "Textures/TexturePictureReading.h"

#include <algorithm>
#include <array>
#include <string>

namespace Weltall
{
	namespace
	{
		constexpr int64 MostFrameIndexBytes = 256LL * 1024 * 1024;
		/** The frames remembered, past which all are looked up again: a scene shows a few hundred. */
		constexpr std::size_t KeptFrames = 8192;
		/** A drawn picture's view has texels for a frame this large at most. */
		constexpr int32 MostFrameTexels = 256;

		std::string_view FrameListText(const std::vector<uint8>& Bytes)
		{
			return {reinterpret_cast<const char*>(Bytes.data()), Bytes.size()};
		}

		/** The texels a part shows. */
		FTextureRegion PartRegion(const FSpriteQuad& Part)
		{
			const uint32 View = PackTextureView(FTexturePage::FromPortAttribute(Part.TexturePage), FClutPosition::FromPortAttribute(Part.Clut));
			const auto Texel = [](int32 Value) { return static_cast<uint8>(std::clamp(Value, 0, 255)); };
			return TextureRegionBetween(View, Texel(std::min<int32>(Part.U0, Part.U1)), Texel(std::min<int32>(Part.V0, Part.V1)),
				Texel(std::max<int32>(Part.U0, Part.U1) - 1), Texel(std::max<int32>(Part.V0, Part.V1) - 1));
		}

		/** What of a part its frame's name is made from, but for its texels, mixed into Hash (FNV-1a, 16 bits at a time). */
		uint64 HashPart(const FSpriteQuad& Part, uint64 Hash)
		{
			std::array<uint16, 14> Values{};
			for (std::size_t Corner = 0; Corner < Part.Corners.size(); ++Corner)
			{
				Values[Corner * 2] = static_cast<uint16>(Part.Corners[Corner][0]);
				Values[Corner * 2 + 1] = static_cast<uint16>(Part.Corners[Corner][1]);
			}
			Values[8] = static_cast<uint16>(Part.U0);
			Values[9] = static_cast<uint16>(Part.U1);
			Values[10] = static_cast<uint16>(Part.V0);
			Values[11] = static_cast<uint16>(Part.V1);
			Values[12] = Part.TexturePage;
			Values[13] = Part.Clut;
			for (const uint16 Value : Values)
			{
				Hash = (Hash ^ Value) * 0x100000001B3ULL;
			}
			return Hash;
		}
	}

	FSpriteFramePacks::FSpriteFramePacks(FReportLine InReport) : Report(std::move(InReport)), Pictures(std::make_shared<FSpriteFramePictures>()) {}

	void FSpriteFramePacks::Empty()
	{
		Pictures = std::make_shared<FSpriteFramePictures>();
		Packs.clear();
		Named.clear();
		Views.clear();
	}

	void FSpriteFramePacks::Add(const FTextureFile& Index, const std::filesystem::path& Root)
	{
		const std::optional<std::vector<uint8>> Lines = Index.Read(Root, MostFrameIndexBytes, Report);
		if (!Lines)
		{
			return;
		}
		const std::optional<FTextureFile> TableFile = Index.Beside(TableName);
		const std::optional<std::vector<uint8>> Table = TableFile && TableFile->Exists() ? TableFile->Read(Root, MostFrameIndexBytes, Report) : std::nullopt;
		const uint32 FirstFile = static_cast<uint32>(Pictures->FileCount());
		const auto Taken = Pictures->Add(FrameListText(*Lines), Table ? FrameListText(*Table) : std::string_view());
		// What it had read of a list with a wrong line stays, and needs its pack.
		Packs.push_back({FirstFile, Index});
		if (!Taken)
		{
			Report(EReport::Warning, "Texture pack's whole frames, " + Index.Name() + ": " + Taken.Error().Message);
			return;
		}
		Report(EReport::Note, "Whole sprite frames found in " + Index.Name() + ": " + std::to_string(*Taken));
	}

	std::optional<FSpriteFramePacks::FFrame> FSpriteFramePacks::Find(const FVram& Vram, std::span<const FSpriteQuad* const> Parts,
		const std::function<bool(const FTextureRegion&)>& HasOwn)
	{
		if (Parts.empty() || Pictures->Num() == 0)
		{
			return std::nullopt;
		}
		uint64 Hash = 0xCBF29CE484222325ULL ^ Parts.size();
		uint32 Revision = 0;
		for (const FSpriteQuad* Part : Parts)
		{
			// Placed by more than one matrix, they are no one frame; the matrix, which changes as the sprite moves, is not looked at further.
			if (Part->Matrix != Parts.front()->Matrix)
			{
				return std::nullopt;
			}
			Hash = HashPart(*Part, Hash);
			const FTextureRegion Region = PartRegion(*Part);
			Revision = std::max({Revision, TextureRegionRevision(Vram, Region), TextureViewClutRevision(Vram, Region.View)});
		}
		if (const auto Known = Named.find(Hash); Known != Named.end() && Known->second.Lineage == Vram.Lineage() && Known->second.Revision == Revision)
		{
			return Known->second.Frame;
		}
		if (Named.size() >= KeptFrames)
		{
			Named.clear();
		}
		FNamed& Entry = Named[Hash];
		Entry = {Vram.Lineage(), Revision, std::nullopt};
		const auto Name = SpriteFrameNameOf(Vram, Parts);
		const auto Picture = Name ? Pictures->Find(*Name) : std::nullopt;
		if (!Picture || Picture->Right - Picture->Left > MostFrameTexels || Picture->Bottom - Picture->Top > MostFrameTexels)
		{
			return std::nullopt;
		}
		for (const FSpriteQuad* Part : Parts)
		{
			if (HasOwn(PartRegion(*Part)))
			{
				return std::nullopt;
			}
		}
		FFrame Frame;
		Frame.Picture = *Picture;
		Frame.Unit = Name->Unit;
		// In the game's other colours it is made from what the frame shows, the same facing either way.
		FSha1 Digest;
		const std::array<uint64, 5> Made{Picture->File, static_cast<uint64>(Picture->Right - Picture->Left) << 32 | static_cast<uint32>(Picture->Bottom - Picture->Top),
			Picture->Shifts, Picture->Shifts != 0 ? std::min(Name->Shown, Name->Turned) : 0, Picture->Shifts != 0 ? std::max(Name->Shown, Name->Turned) : 0};
		Digest.Update({reinterpret_cast<const uint8*>(Made.data()), sizeof(Made)});
		Frame.Key = AssetKeyOfDigest(Digest.Finish());
		uint32& View = Views[Frame.Key];
		if (View == 0)
		{
			View = FDrawnPicture::FirstView + static_cast<uint32>(Views.size());
		}
		Frame.View = View;
		Entry.Frame = Frame;
		return Frame;
	}

	std::function<std::shared_ptr<FTextureModImage>()> FSpriteFramePacks::Maker(const std::filesystem::path& Root, const FVram& Vram, std::span<const FSpriteQuad* const> Parts,
		const FFrame& Frame, int64 MaxPixels) const
	{
		const FPack* From = nullptr;
		for (const FPack& Pack : Packs)
		{
			if (Pack.FirstFile <= Frame.Picture.File)
			{
				From = &Pack;
			}
		}
		const std::string& Relative = Pictures->File(Frame.Picture.File);
		const std::optional<FTextureFile> File = From != nullptr ? From->Index.Beside(Relative) : std::nullopt;
		if (!File)
		{
			Report(EReport::Warning, "Texture pack has no " + Relative + ", which its list of whole frames names");
			return []() { return std::shared_ptr<FTextureModImage>(); };
		}
		FSpriteFrameColors Colors;
		if (Frame.Picture.Shifts != 0)
		{
			Colors = SpriteFrameColorsUnder(Vram, Parts, Frame.Picture);
		}
		return [Report = Report, Root, File = *File, Listed = std::shared_ptr<const FSpriteFramePictures>(Pictures), Shifts = Frame.Picture.Shifts, Colors = std::move(Colors),
			MaxPixels]() -> std::shared_ptr<FTextureModImage>
		{
			std::shared_ptr<FTextureModImage> Picture = ReadTexturePicture(Root, File, Report);
			if (!Picture)
			{
				return nullptr;
			}
			if (static_cast<int64>(Picture->Width) * Picture->Height > MaxPixels)
			{
				Report(EReport::Warning, "Texture replacement is too large: " + File.Name());
				return nullptr;
			}
			Picture->bKindsFromAlpha = true;
			if (Shifts != 0)
			{
				FImageRgba8 Moved{Picture->Width, Picture->Height, std::move(Picture->Rgba)};
				ShiftSpriteFrameColors(Moved, Listed->Shifts(Shifts), Colors);
				Picture->Rgba = std::move(Moved.Pixels);
			}
			return Picture;
		};
	}
}
