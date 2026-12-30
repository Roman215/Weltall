#include "Textures/TextureModFiles.h"

#include "Foundation/AssetKey.h"
#include "Foundation/PathText.h"
#include "Foundation/WrittenText.h"
#include "Graphics/PictureFile.h"
#include "Graphics/Png.h"
#include "Textures/TexturePackChoices.h"
#include "Textures/TexturePictureReading.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>

namespace Weltall
{
	namespace
	{
		constexpr int64 MostLayoutBytes = 16LL * 1024 * 1024;
		/** As many pixels as fit a picture's bytes in 32 bits: a sheet's, whatever its pictures may be. */
		constexpr int64 MostSheetPixels = 0x7FFFFFFF / 4;

		char LowerCase(char Character)
		{
			return Character >= 'A' && Character <= 'Z' ? static_cast<char>(Character - 'A' + 'a') : Character;
		}

		/** A path's file name without its extension, and the extension after its dot, in lower case. */
		struct FNameParts
		{
			std::string_view Stem;
			std::string Extension;
		};

		FNameParts PartsOf(std::string_view Within)
		{
			const std::string_view Name = Within.substr(Within.rfind('/') + 1);
			const std::size_t Dot = Name.rfind('.');
			FNameParts Parts{Name.substr(0, Dot), Dot == std::string_view::npos ? std::string() : std::string(Name.substr(Dot + 1))};
			std::ranges::transform(Parts.Extension, Parts.Extension.begin(), LowerCase);
			return Parts;
		}

		/** Whether a picture may stand for a region Across x Down texels: no more than the largest scale each way. */
		bool Fits(const FPngSize& Size, int32 Across, int32 Down)
		{
			return Size.Width >= 1 && Size.Height >= 1 && Size.Width <= static_cast<int64>(Across) * FTextureModFiles::MaxScale &&
				Size.Height <= static_cast<int64>(Down) * FTextureModFiles::MaxScale;
		}

		/** Where texel At of a sheet Texels long lies in its PNG Pixels long: the nearest pixel edge. */
		int32 SheetEdge(int32 At, int32 Pixels, int32 Texels)
		{
			return static_cast<int32>((static_cast<int64>(At) * Pixels * 2 + Texels) / (static_cast<int64>(Texels) * 2));
		}

		/** A replacement's PNG and its size. */
		struct FOpenPng
		{
			std::vector<uint8> Bytes;
			FPngSize Size;
		};

		std::optional<FOpenPng> OpenPng(const std::filesystem::path& Root, const FTextureFile& File, const FReportLine& Report)
		{
			std::optional<std::vector<uint8>> Bytes = File.Read(Root, MaxTexturePictureBytes, Report);
			if (!Bytes)
			{
				return std::nullopt;
			}
			const std::optional<FPngSize> Size = PngSize(*Bytes);
			if (!Size)
			{
				Report(EReport::Warning, "Cannot read texture replacement: " + File.Name());
				return std::nullopt;
			}
			return FOpenPng{std::move(*Bytes), *Size};
		}

		std::string TimesText(int32 Width, int32 Height)
		{
			return std::to_string(FTextureModFiles::MaxScale) + " times " + std::to_string(Width) + " x " + std::to_string(Height) + " pixels: ";
		}

		FTextureModFiles::FRead ReadReplacement(const std::filesystem::path& Root, const FTextureFile& File, int32 Width, int32 Height, int64 MaxPixels,
			const FReportLine& Report)
		{
			FTextureModFiles::FRead Read;
			Read.bFailed = true;
			const std::optional<FOpenPng> Png = OpenPng(Root, File, Report);
			if (!Png)
			{
				return Read;
			}
			if (!Fits(Png->Size, Width, Height))
			{
				Report(EReport::Warning, "Texture replacement must be at most " + TimesText(Width, Height) + File.Name());
				return Read;
			}
			Read.Width = Png->Size.Width;
			Read.Height = Png->Size.Height;
			if (static_cast<int64>(Read.Width) * Read.Height > MaxPixels)
			{
				Read.bFailed = false;
				return Read;
			}
			auto Picture = ReadPng(Png->Bytes, MaxPixels);
			if (!Picture)
			{
				Report(EReport::Warning, "Cannot decode texture replacement: " + File.Name() + ": " + Picture.Error().Message);
				return Read;
			}
			Read.Image = std::make_shared<FTextureModImage>();
			Read.Image->Width = Read.Width;
			Read.Image->Height = Read.Height;
			Read.Image->Rgba = std::move(Picture->Pixels);
			Read.bFailed = false;
			return Read;
		}

		/** Every picture of a sheet, cut from the PNG at its cells' places scaled as the PNG is to the layout. */
		void ReadSheet(const std::filesystem::path& Root, const FTextureFile& File, const FTextureSheetLayout& Layout, FTextureModFiles::FDecoded& Decoded, int32 Width,
			int32 Height, const FReportLine& Report)
		{
			Decoded.Read.bFailed = true;
			const std::optional<FOpenPng> Png = OpenPng(Root, File, Report);
			if (!Png)
			{
				return;
			}
			if (!Fits(Png->Size, Layout.Width, Layout.Height))
			{
				Report(EReport::Warning, "Texture sheet must be at most " + TimesText(Layout.Width, Layout.Height) + File.Name());
				return;
			}
			const auto Sheet = ReadPng(Png->Bytes, MostSheetPixels);
			if (!Sheet)
			{
				Report(EReport::Warning, "Cannot decode texture sheet: " + File.Name() + ": " + Sheet.Error().Message);
				return;
			}
			for (const FTextureSheetCell& Cell : Layout.Cells)
			{
				const int32 Left = SheetEdge(Cell.X, Sheet->Width, Layout.Width);
				const int32 Top = SheetEdge(Cell.Y, Sheet->Height, Layout.Height);
				if (Left >= Sheet->Width || Top >= Sheet->Height)
				{
					continue;
				}
				const int32 Right = std::clamp(SheetEdge(Cell.X + Cell.Width, Sheet->Width, Layout.Width), Left + 1, Sheet->Width);
				const int32 Bottom = std::clamp(SheetEdge(Cell.Y + Cell.Height, Sheet->Height, Layout.Height), Top + 1, Sheet->Height);
				const std::shared_ptr<FTextureModImage> Image = std::make_shared<FTextureModImage>();
				Image->Width = Right - Left;
				Image->Height = Bottom - Top;
				const std::size_t RowBytes = static_cast<std::size_t>(Image->Width) * 4;
				Image->Rgba.resize(RowBytes * static_cast<std::size_t>(Image->Height));
				for (int32 Row = 0; Row < Image->Height; ++Row)
				{
					std::memcpy(&Image->Rgba[static_cast<std::size_t>(Row) * RowBytes],
						&Sheet->Pixels[(static_cast<std::size_t>(Top + Row) * static_cast<std::size_t>(Sheet->Width) + static_cast<std::size_t>(Left)) * 4], RowBytes);
				}
				if (Cell.Key != Decoded.Key)
				{
					Decoded.Others.emplace_back(Cell.Key, Image);
					continue;
				}
				if (Cell.Width != Width || Cell.Height != Height)
				{
					Report(EReport::Warning, "Texture sheet " + File.Name() + " holds key " + AssetKeyName(Cell.Key) + " at " + std::to_string(Cell.Width) + " x " +
						std::to_string(Cell.Height) + ", where it is drawn " + std::to_string(Width) + " x " + std::to_string(Height));
					continue;
				}
				Decoded.Read = {Image, Image->Width, Image->Height, false};
			}
		}
	}

	FTextureModFiles::FTextureModFiles(FReportLine InReport) : Report(InReport), Beetle(InReport), SpriteFrames(InReport), SurfacePictures(InReport) {}

	void FTextureModFiles::Empty()
	{
		Pngs.clear();
		Sheets.clear();
		Cells.clear();
		Beetle.Empty();
		SpriteFrames.Empty();
		SurfacePictures.Empty();
	}

	int32 FTextureModFiles::AddSheets(std::span<const FFoundTextureFile> Layouts)
	{
		int32 Repeated = 0;
		for (const auto& [File, Within] : Layouts)
		{
			const std::optional<FTextureFile> Png = File.Beside(std::string(PartsOf(Within).Stem) + ".png");
			if (!Png || !Png->Exists())
			{
				continue;
			}
			const std::optional<std::vector<uint8>> Bytes = File.Read(Root, MostLayoutBytes, Report);
			if (!Bytes)
			{
				continue;
			}
			auto Layout = ReadTextureSheetLayout(WrittenText(*Bytes));
			if (!Layout)
			{
				Report(EReport::Warning, "Texture sheet layout " + File.Name() + ": " + Layout.Error().Message);
				continue;
			}
			const std::size_t Sheet = Sheets.size();
			Sheets.push_back(std::make_shared<const FSheet>(FSheet{*Png, std::move(*Layout)}));
			for (const FTextureSheetCell& Cell : Sheets[Sheet]->Layout.Cells)
			{
				if (Contains(Cell.Key))
				{
					++Repeated;
					continue;
				}
				Cells.emplace(Cell.Key, Sheet);
			}
		}
		return Repeated;
	}

	void FTextureModFiles::Find(const std::filesystem::path& Folder, const std::filesystem::path& InRoot, std::span<const std::string> Off)
	{
		Empty();
		Root = InRoot;
		int32 Repeated = 0;
		int32 PackRepeated = 0;
		int32 Unread = 0;
		int32 Pages = 0;
		int32 Left = 0;
		std::vector<FFoundTextureFile> Layouts;
		FindTextureFiles(Folder, Root, OpenLinked, Report, [&](FFoundTextureFile&& Found)
		{
			if (!Off.empty() && HasPackName(Off, TexturePackOf(Found.Within)))
			{
				++Left;
				return;
			}
			const FNameParts Parts = PartsOf(Found.Within);
			if (Parts.Extension == "tsv")
			{
				Layouts.push_back(std::move(Found));
				return;
			}
			if (const auto Key = Parts.Extension == "png" ? AssetKeyOfName(Parts.Stem) : std::nullopt)
			{
				Repeated += Pngs.try_emplace(*Key, std::move(Found.File)).second ? 0 : 1;
				return;
			}
			if (Found.Within.ends_with(FSpriteFramePacks::IndexPath))
			{
				SpriteFrames.Add(Found.File, Root);
				return;
			}
			if (FSurfacePacks::IsIndex(Found.Within))
			{
				SurfacePictures.Add(Found.File, Root);
				return;
			}
			if (const std::optional<uint64> Ground = FSurfacePacks::GroundOfIndex(Found.Within))
			{
				SurfacePictures.AddGround(*Ground, std::move(Found.File));
				return;
			}
			const auto Name = BeetleTextureNameOf(Parts.Stem);
			if (!Name)
			{
				return;
			}
			if (!IsPictureExtension(Parts.Extension))
			{
				Unread += Parts.Extension == "dds" ? 1 : 0;
				return;
			}
			// Pages packs name whole VRAM pages rather than uploads.
			static constexpr std::string_view PagesFolder = "-texture-replacements-pages/";
			if (!std::ranges::search(Found.Within, PagesFolder, {}, LowerCase).empty())
			{
				++Pages;
				return;
			}
			const int32 Depth = static_cast<int32>(std::ranges::count(Found.Within, '/'));
			PackRepeated += Beetle.Add(*Name, std::move(Found.File), Depth) ? 0 : 1;
		});
		Repeated += AddSheets(Layouts);
		Report(EReport::Note, "Texture replacements found in " + PathText(Folder) + ": " + std::to_string(Pngs.size()) + ", and " + std::to_string(Cells.size()) + " on " +
			std::to_string(Sheets.size()) + " sheets");
		if (Left > 0)
		{
			Report(EReport::Note, std::to_string(Left) + " files of the packs turned off left out");
		}
		if (Repeated > 0)
		{
			Report(EReport::Warning, std::to_string(Repeated) + " texture replacements repeat another's key; the first by path is used");
		}
		if (Beetle.Num() > 0)
		{
			Report(EReport::Note, "Texture pack pictures found: " + std::to_string(Beetle.Num()) + ", and " + std::to_string(PackRepeated) +
				" more of the same names in folders farther in, not used");
		}
		if (const std::size_t Surfaces = SurfacePictures.Pictures().Num(); Surfaces > 0)
		{
			Report(EReport::Note, "Texture packs' surfaces drawn whole: " + std::to_string(Surfaces));
		}
		if (Unread > 0)
		{
			Report(EReport::Warning, std::to_string(Unread) + " texture pack pictures are DDS, which are not read: convert them to PNG");
		}
		if (Pages > 0)
		{
			Report(EReport::Warning, std::to_string(Pages) + " texture pack pictures name whole VRAM pages (a -texture-replacements-pages folder), which are not read");
		}
	}

	std::function<FTextureModFiles::FDecoded()> FTextureModFiles::Reader(uint64 Key, int32 Width, int32 Height, int64 MaxPixels) const
	{
		if (const std::optional<std::size_t> OnSheet = SheetOf(Key))
		{
			return [Report = Report, Root = Root, Sheet = Sheets[*OnSheet], Key, Width, Height]()
			{
				FDecoded Decoded;
				Decoded.Key = Key;
				ReadSheet(Root, Sheet->Png, Sheet->Layout, Decoded, Width, Height, Report);
				return Decoded;
			};
		}
		const auto File = Pngs.find(Key);
		if (File == Pngs.end())
		{
			return {};
		}
		return [Report = Report, Root = Root, File = File->second, Key, Width, Height, MaxPixels]()
		{
			return FDecoded{Key, ReadReplacement(Root, File, Width, Height, MaxPixels, Report), {}};
		};
	}

	std::optional<std::size_t> FTextureModFiles::SheetOf(uint64 Key) const
	{
		const auto OnSheet = Cells.find(Key);
		return OnSheet != Cells.end() ? std::optional(OnSheet->second) : std::nullopt;
	}
}
