#include "Textures/BeetleTexturePacks.h"

#include "Foundation/AssetKey.h"
#include "Foundation/Sha1.h"
#include "Textures/TexturePictureReading.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <span>
#include <string>

namespace Weltall
{
	namespace
	{
		/** The pictures kept decoded for the regions that share them: a battle HUD's colouring is 13 MB. */
		constexpr int64 KeptPictureBytes = 192LL * 1024 * 1024;

		uint64 BeetleFileKey(const FBeetleTextureName& Name)
		{
			return static_cast<uint64>(Name.Upload) << 32 | Name.Palette;
		}

		int32 TexelsInUnit(const FTextureRegion& Region)
		{
			const ETextureDepth Depth = TextureViewPage(Region.View).Depth;
			return Depth == ETextureDepth::Indexed4 ? 4 : Depth == ETextureDepth::Indexed8 ? 2 : 1;
		}

		template <typename T>
		std::span<const uint8> BytesOf(const T& Value)
		{
			return {reinterpret_cast<const uint8*>(&Value), sizeof(Value)};
		}
	}

	/**
	 * The packs' pictures read lately, shared by the makers on worker threads: one reading of a file at a time, the others
	 * asking for it waiting for that one, the least lately used let go past a budget. A picture that failed stays failed.
	 */
	class FBeetlePictureCache
	{
	public:
		std::shared_ptr<const FTextureModImage> Get(const std::filesystem::path& Root, const FTextureFile& File, const FReportLine& Report)
		{
			const std::string Name = File.Name();
			std::shared_ptr<FEntry> Entry;
			{
				const std::lock_guard<std::mutex> Lock(Guard);
				std::shared_ptr<FEntry>& Found = Entries[Name];
				if (!Found)
				{
					Found = std::make_shared<FEntry>();
				}
				Entry = Found;
				Entry->LastUse = ++Uses;
			}
			const std::lock_guard<std::mutex> Reading(Entry->Reading);
			if (Entry->bRead)
			{
				return Entry->Picture;
			}
			Entry->Picture = ReadTexturePicture(Root, File, Report);
			Entry->bRead = true;
			if (Entry->Picture)
			{
				const std::lock_guard<std::mutex> Lock(Guard);
				if (const auto Kept = Entries.find(Name); Kept != Entries.end() && Kept->second == Entry)
				{
					Entry->Bytes = Entry->Picture->Bytes();
					Total += Entry->Bytes;
					Trim(Name);
				}
			}
			return Entry->Picture;
		}

	private:
		struct FEntry
		{
			std::mutex Reading;
			std::shared_ptr<const FTextureModImage> Picture;
			bool bRead = false;
			int64 Bytes = 0;
			uint64 LastUse = 0;
		};

		void Trim(const std::string& Keep)
		{
			while (Total > KeptPictureBytes)
			{
				auto Oldest = Entries.end();
				for (auto Entry = Entries.begin(); Entry != Entries.end(); ++Entry)
				{
					if (Entry->second->Bytes > 0 && Entry->first != Keep && (Oldest == Entries.end() || Entry->second->LastUse < Oldest->second->LastUse))
					{
						Oldest = Entry;
					}
				}
				if (Oldest == Entries.end())
				{
					return;
				}
				Total -= Oldest->second->Bytes;
				Entries.erase(Oldest);
			}
		}

		std::mutex Guard;
		std::unordered_map<std::string, std::shared_ptr<FEntry>> Entries;
		int64 Total = 0;
		uint64 Uses = 0;
	};

	FBeetleTexturePacks::FBeetleTexturePacks(FReportLine InReport) : Report(std::move(InReport)), Pictures(std::make_shared<FBeetlePictureCache>()) {}

	void FBeetleTexturePacks::Empty()
	{
		Files.clear();
		Used.clear();
		Pictures = std::make_shared<FBeetlePictureCache>();
	}

	bool FBeetleTexturePacks::Add(const FBeetleTextureName& Name, FTextureFile File, int32 Depth)
	{
		const auto [Taken, bNew] = Files.try_emplace(BeetleFileKey(Name));
		if (bNew || Depth < Taken->second.Depth)
		{
			Taken->second = {std::move(File), Depth};
		}
		return bNew;
	}

	std::optional<FBeetleTextureName> FBeetleTexturePacks::NameOf(const FBeetleTexturePart& Part) const
	{
		// A pack made with Beetle's Reduce Palette Range option names a part by the colours its upload uses, where it has such a file.
		for (const uint32 Palette : {Part.Palette, Part.ReducedPalette})
		{
			const FBeetleTextureName Name{Part.Upload, Palette};
			if (Files.contains(BeetleFileKey(Name)))
			{
				return Name;
			}
		}
		return std::nullopt;
	}

	const FTextureFile* FBeetleTexturePacks::FileOf(const FBeetleTexturePart& Part, FBeetleTextureName& Name) const
	{
		if ((ShownKinds & (1u << static_cast<uint32>(Part.Kind))) == 0)
		{
			return nullptr;
		}
		const std::optional<FBeetleTextureName> Named = NameOf(Part);
		if (!Named)
		{
			return nullptr;
		}
		Name = *Named;
		return &Files.find(BeetleFileKey(Name))->second.File;
	}

	void FBeetleTexturePacks::AddPartRegions(const FVram& Vram, const FTextureRegion& Region, std::vector<FTextureRegion>& Regions) const
	{
		if (Files.empty())
		{
			return;
		}
		for (const auto& [File, Part] : PartsOf(Vram, Region).Parts)
		{
			Regions.push_back({Region.View, static_cast<uint8>(Region.PictureFirstU() + Part.U), static_cast<uint8>(Region.PictureFirstV() + Part.V),
				static_cast<uint16>(Part.Width), static_cast<uint16>(Part.Height)});
		}
	}

	FBeetleTexturePacks::FCover FBeetleTexturePacks::PartsOf(const FVram& Vram, const FTextureRegion& Region) const
	{
		FCover Found;
		const auto Look = [&](EVramUnits Whose)
		{
			FBeetleTextureName Name;
			for (const FBeetleTexturePart& Part : BeetleTextureParts(Vram, Region, Whose))
			{
				if (const FTextureFile* const File = FileOf(Part, Name))
				{
					Found.Parts.push_back({*File, Part});
				}
			}
			// Some packs name a sprite's pieces by the piece drawn, where the game brings its sheet in otherwise.
			const auto Drawn = Found.Parts.empty() && Region != WholeTextureView(Region.View) ? BeetleDrawnPart(Vram, Region, Whose) : std::nullopt;
			if (const FTextureFile* const File = Drawn ? FileOf(*Drawn, Name) : nullptr)
			{
				Found.Parts.push_back({*File, *Drawn});
			}
		};
		Look(EVramUnits::Shown);
		if (Found.Parts.empty())
		{
			const FClutPosition Clut = TextureViewClut(Region.View);
			Found.Recolouring = Vram.RecolouringAt(Clut.X, Clut.Y);
			if (Found.Recolouring != nullptr)
			{
				Look(EVramUnits::Own);
			}
		}
		return Found;
	}

	std::optional<FBeetleTexturePacks::FCover> FBeetleTexturePacks::Cover(const FVram& Vram, const FTextureRegion& Region, uint64 RegionKey) const
	{
		if (Files.empty())
		{
			return std::nullopt;
		}
		FCover Found = PartsOf(Vram, Region);
		if (Found.Parts.empty())
		{
			return std::nullopt;
		}
		FSha1 Hash;
		Hash.Update(BytesOf(RegionKey));
		for (const auto& [File, Part] : Found.Parts)
		{
			const FBeetleTextureName Name = NameOf(Part).value_or(FBeetleTextureName{});
			const std::array<int32, 8> Placed{Part.UploadUnitsWide, Part.UploadUnitsHigh, Part.FromU, Part.FromV, Part.U, Part.V, Part.Width, Part.Height};
			Hash.Update(BytesOf(Name));
			Hash.Update(BytesOf(Placed));
			if (Used.insert(BeetleFileKey(Name)).second)
			{
				Report(EReport::Detail, "Texture pack picture in use: " + File.Name());
			}
		}
		Found.Key = AssetKeyOfDigest(Hash.Finish());
		return Found;
	}

	std::function<std::shared_ptr<FTextureModImage>()> FBeetleTexturePacks::Maker(const std::filesystem::path& Root, const FVram& Vram, const FTextureRegion& Region,
		FCover Cover, int64 MaxPixels) const
	{
		return [Root, Report = Report, Pictures = Pictures, Original = DecodeTextureRegionKinds(Vram, Region), Cover = std::move(Cover),
			Per = TexelsInUnit(Region), MaxPixels]() -> std::shared_ptr<FTextureModImage>
		{
			struct FRead
			{
				const FPart* Part = nullptr;
				std::shared_ptr<const FTextureModImage> Picture;
				double ScaleU = 1.0;
				int32 ScaleV = 1;
			};
			std::vector<FRead> Reads;
			double Largest = 1.0;
			for (const FPart& Part : Cover.Parts)
			{
				std::shared_ptr<const FTextureModImage> Picture = Pictures->Get(Root, Part.File, Report);
				if (!Picture)
				{
					continue;
				}
				// Beetle's scale: the picture's width over the upload's in units, and its height over the upload's rows, in whole numbers.
				const int32 PerUnit = Picture->Width / std::max(1, Part.Part.UploadUnitsWide);
				const int32 PerRow = Picture->Height / std::max(1, Part.Part.UploadUnitsHigh);
				if (PerUnit == 0 || PerRow == 0)
				{
					Report(EReport::Warning, "Texture pack picture is smaller than its upload's " + std::to_string(Part.Part.UploadUnitsWide) + " x " +
						std::to_string(Part.Part.UploadUnitsHigh) + " units: " + Part.File.Name());
					continue;
				}
				const FRead Read{&Part, std::move(Picture), static_cast<double>(PerUnit) / Per, PerRow};
				Largest = std::max({Largest, Read.ScaleU, static_cast<double>(Read.ScaleV)});
				Reads.push_back(Read);
			}
			if (Reads.empty())
			{
				return nullptr;
			}
			int32 Scale = std::min(static_cast<int32>(std::ceil(std::min(Largest, static_cast<double>(MaxScale)))), MaxScale);
			while (Scale > 1 && static_cast<int64>(Original.Width) * Scale * Original.Height * Scale > MaxPixels)
			{
				--Scale;
			}
			const std::shared_ptr<FTextureModImage> Made = std::make_shared<FTextureModImage>();
			Made->Width = Original.Width * Scale;
			Made->Height = Original.Height * Scale;
			Made->bKindsFromAlpha = true;
			Made->Rgba.resize(static_cast<std::size_t>(Made->Width) * static_cast<std::size_t>(Made->Height) * 4);
			uint8* Pixel = Made->Rgba.data();
			for (int32 Y = 0; Y < Made->Height; ++Y)
			{
				for (int32 X = 0; X < Made->Width; ++X, Pixel += 4)
				{
					std::memcpy(Pixel, &Original.Pixels[(static_cast<std::size_t>(Y / Scale) * static_cast<std::size_t>(Original.Width) + static_cast<std::size_t>(X / Scale)) * 4], 4);
				}
			}
			for (const FRead& Read : Reads)
			{
				const FBeetleTexturePart& Part = Read.Part->Part;
				const FTextureModImage& Picture = *Read.Picture;
				FImageRgba8 Piece{Part.Width * Scale, Part.Height * Scale, {}};
				Piece.Pixels.resize(static_cast<std::size_t>(Piece.Width) * static_cast<std::size_t>(Piece.Height) * 4);
				uint8* Out = Piece.Pixels.data();
				for (int32 Y = 0; Y < Piece.Height; ++Y)
				{
					const double V = Part.FromV + (Y + 0.5) / Scale;
					const int32 Row = std::min(static_cast<int32>(V * Read.ScaleV), Picture.Height - 1);
					for (int32 X = 0; X < Piece.Width; ++X, Out += 4)
					{
						const double U = Part.FromU + (X + 0.5) / Scale;
						const int32 Column = std::min(static_cast<int32>(U * Read.ScaleU), Picture.Width - 1);
						const uint8* const In = &Picture.Rgba[(static_cast<std::size_t>(Row) * static_cast<std::size_t>(Picture.Width) + static_cast<std::size_t>(Column)) * 4];
						const bool bDrawn = In[3] != 0;
						Out[0] = bDrawn ? In[0] : uint8{0};
						Out[1] = bDrawn ? In[1] : uint8{0};
						Out[2] = bDrawn ? In[2] : uint8{0};
						Out[3] = !bDrawn ? TexelKindAlpha::Transparent : In[3] == 255 ? TexelKindAlpha::Plain : TexelKindAlpha::SemiTransparent;
					}
				}
				if (Cover.Recolouring != nullptr)
				{
					Cover.Recolouring(Piece);
				}
				for (int32 Y = 0; Y < Piece.Height; ++Y)
				{
					const std::size_t Wide = static_cast<std::size_t>(Piece.Width) * 4;
					std::memcpy(&Made->Rgba[(static_cast<std::size_t>(Part.V * Scale + Y) * static_cast<std::size_t>(Made->Width) + static_cast<std::size_t>(Part.U * Scale)) * 4],
						&Piece.Pixels[static_cast<std::size_t>(Y) * Wide], Wide);
				}
			}
			return Made;
		};
	}
}
