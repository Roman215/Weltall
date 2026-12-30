#include "Textures/SpriteFramePacks.h"

#include "Foundation/AssetKey.h"
#include "Foundation/Sha1.h"
#include "Graphics/SpriteFramePoses.h"
#include "Textures/TexturePictureReading.h"

#include <algorithm>
#include <array>
#include <bit>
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

		bool IsSemiTransparent(const FSpriteQuad& Part) { return (Part.ColorCode >> 25 & 1) != 0; }

		/** The key of a picture: its file and size, the frame it takes its other colours from, whether it blends, and the port's recolouring. */
		uint64 PictureKey(const FSpriteFramePicture& Picture, const FSpriteFrameName& Name, bool bBlends, FPictureRecolouring Recolouring)
		{
			// The same facing either way.
			const std::array<uint64, 6> Made{Picture.File, static_cast<uint64>(Picture.Right - Picture.Left) << 32 | static_cast<uint32>(Picture.Bottom - Picture.Top),
				static_cast<uint64>(bBlends) << 32 | Picture.Shifts, Picture.Shifts != 0 ? std::min(Name.Shown, Name.Turned) : 0,
				Picture.Shifts != 0 ? std::max(Name.Shown, Name.Turned) : 0, reinterpret_cast<std::uintptr_t>(Recolouring)};
			FSha1 Digest;
			Digest.Update({reinterpret_cast<const uint8*>(Made.data()), sizeof(Made)});
			return AssetKeyOfDigest(Digest.Finish());
		}

		/** The texels a part shows. */
		FTextureRegion PartRegion(const FSpriteQuad& Part)
		{
			const uint32 View = PackTextureView(FTexturePage::FromPortAttribute(Part.TexturePage), FClutPosition::FromPortAttribute(Part.Clut));
			const auto Texel = [](int32 Value) { return static_cast<uint8>(std::clamp(Value, 0, 255)); };
			return TextureRegionBetween(View, Texel(std::min<int32>(Part.U0, Part.U1)), Texel(std::min<int32>(Part.V0, Part.V1)),
				Texel(std::max<int32>(Part.U0, Part.U1) - 1), Texel(std::max<int32>(Part.V0, Part.V1) - 1));
		}

		/** What of a part its frame's picture is found by, but for its texels, mixed into Hash (FNV-1a, 16 bits at a time). */
		uint64 HashPart(const FSpriteQuad& Part, uint64 Hash)
		{
			std::array<uint16, 16> Values{};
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
			Values[14] = static_cast<uint16>(Part.OriginalAcross);
			Values[15] = IsSemiTransparent(Part) ? 1 : 0;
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
		const auto Beside = [this, &Index, &Root](std::string_view Name)
		{
			const std::optional<FTextureFile> File = Index.Beside(Name);
			return (File && File->Exists() ? File->Read(Root, MostFrameIndexBytes, Report) : std::nullopt).value_or(std::vector<uint8>());
		};
		const std::vector<uint8> Table = Beside(TableName);
		const std::vector<uint8> Parts = Beside(PartsName);
		const uint32 FirstFile = static_cast<uint32>(Pictures->FileCount());
		const auto Taken = Pictures->Add({FrameListText(*Lines), FrameListText(Table), FrameListText(Parts)});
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
			Hash = HashPart(*Part, Hash);
			// The matrix, which changes as the sprite moves, counts for nothing but where it puts a part among the others.
			if (Part->Matrix != Parts.front()->Matrix)
			{
				const std::optional<FSpriteCorners> Corners = SpritePartCorners(Parts.front()->Matrix, *Part);
				if (!Corners)
				{
					return std::nullopt;
				}
				for (const std::array<float, 2>& Corner : *Corners)
				{
					Hash = (Hash ^ std::bit_cast<uint32>(Corner[0])) * 0x100000001B3ULL;
					Hash = (Hash ^ std::bit_cast<uint32>(Corner[1])) * 0x100000001B3ULL;
				}
			}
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
		FFrame Frame;
		FSpriteFrameName Name;
		const auto IsListed = [&](EVramUnits Whose)
		{
			Name = SpriteFrameNameOf(Vram, Parts, Whose).value_or(FSpriteFrameName{});
			if (const auto Picture = Name.Unit > 0.0f ? Pictures->Find(Name) : std::nullopt)
			{
				Frame.Picture = *Picture;
				Frame.Corners = SpriteFrameCorners(*Picture, Name.Unit);
				return true;
			}
			auto Pose = Pictures->Poses().Find(Vram, Parts, Whose);
			if (Pose)
			{
				Frame.Picture = Pose->Picture;
				Frame.Corners = Pose->Corners;
				Frame.Cuts = std::move(Pose->Cuts);
			}
			return Pose.has_value();
		};
		if (!IsListed(EVramUnits::Shown))
		{
			for (const FSpriteQuad* Part : Parts)
			{
				const FClutPosition Clut = FClutPosition::FromPortAttribute(Part->Clut);
				Frame.Recolouring = Frame.Recolouring != nullptr ? Frame.Recolouring : Vram.RecolouringAt(Clut.X, Clut.Y);
			}
			if (Frame.Recolouring == nullptr || !IsListed(EVramUnits::Own))
			{
				return std::nullopt;
			}
		}
		if (Frame.Picture.Right - Frame.Picture.Left > MostFrameTexels || Frame.Picture.Bottom - Frame.Picture.Top > MostFrameTexels)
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
		Frame.bBlends = IsSemiTransparent(*Parts.front()) && SpriteFrameBlends(Vram, Parts);
		Frame.Key = PictureKey(Frame.Picture, Name, Frame.bBlends, Frame.Recolouring);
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
		FChange Change{Frame.Picture.Shifts, {}, Frame.bBlends, Frame.Recolouring};
		if (Change.Shifts != 0)
		{
			Change.Colors = SpriteFrameColorsUnder(Vram, Parts, Frame.Picture, Frame.Recolouring != nullptr ? EVramUnits::Own : EVramUnits::Shown);
		}
		return Reader(Root, Frame.Picture.File, std::move(Change), MaxPixels);
	}

	std::vector<FSpriteFramePacks::FMate> FSpriteFramePacks::Mates(const FFrame& Frame) const
	{
		std::vector<FMate> Mates;
		for (const FSpriteFramePicture& Picture : Pictures->Group(Frame.Picture.Group))
		{
			Mates.push_back({PictureKey(Picture, {}, false, Frame.Recolouring), Picture.File, Frame.Recolouring});
		}
		return Mates;
	}

	std::function<std::shared_ptr<FTextureModImage>()> FSpriteFramePacks::MateMaker(const std::filesystem::path& Root, const FMate& Mate, int64 MaxPixels) const
	{
		return Reader(Root, Mate.File, {.Recolouring = Mate.Recolouring}, MaxPixels);
	}

	std::function<std::shared_ptr<FTextureModImage>()> FSpriteFramePacks::Reader(const std::filesystem::path& Root, uint32 Number, FChange Change, int64 MaxPixels) const
	{
		const FPack* From = nullptr;
		for (const FPack& Pack : Packs)
		{
			if (Pack.FirstFile <= Number)
			{
				From = &Pack;
			}
		}
		const std::string& Relative = Pictures->File(Number);
		const std::optional<FTextureFile> File = From != nullptr ? From->Index.Beside(Relative) : std::nullopt;
		if (!File)
		{
			Report(EReport::Warning, "Texture pack has no " + Relative + ", which its list of whole frames names");
			return []() { return std::shared_ptr<FTextureModImage>(); };
		}
		return [Report = Report, Root, File = *File, Listed = std::shared_ptr<const FSpriteFramePictures>(Pictures), Change = std::move(Change),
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
			if (Change.Shifts != 0 || Change.Recolouring != nullptr)
			{
				FImageRgba8 Moved{Picture->Width, Picture->Height, std::move(Picture->Rgba)};
				if (Change.Shifts != 0)
				{
					ShiftSpriteFrameColors(Moved, Listed->Shifts(Change.Shifts), Change.Colors);
				}
				if (Change.Recolouring != nullptr)
				{
					Change.Recolouring(Moved);
				}
				Picture->Rgba = std::move(Moved.Pixels);
			}
			for (std::size_t Alpha = 3; Change.bBlends && Alpha < Picture->Rgba.size(); Alpha += 4)
			{
				Picture->Rgba[Alpha] = std::min(Picture->Rgba[Alpha], TexelKindAlpha::SemiTransparent);
			}
			return Picture;
		};
	}
}
