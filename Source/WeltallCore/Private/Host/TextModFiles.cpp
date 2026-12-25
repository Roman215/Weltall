#include "Host/TextModFiles.h"

#include "Foundation/PathText.h"
#include "Foundation/WholeFiles.h"
#include "Graphics/Png.h"
#include "Media/DiscAssets.h"
#include "Media/GameFileIndex.h"
#include "Media/GameLibrary.h"
#include "Textures/TexturePngFiles.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	namespace
	{
		/** The largest font sheet picture read: the grid at sixteen times its size, compressed, and its pixels. */
		constexpr int64 MostFontPictureBytes = 64LL * 1024 * 1024;
		constexpr int64 MostFontPicturePixels = 64LL * 1024 * 1024;

		std::optional<FRgbaPicture> ReadFontPicture(const std::filesystem::path& File)
		{
			std::error_code Error;
			const std::uintmax_t Size = std::filesystem::file_size(File, Error);
			if (Error || Size > static_cast<std::uintmax_t>(MostFontPictureBytes))
			{
				return std::nullopt;
			}
			const auto Bytes = ReadWholeFile(File);
			if (!Bytes || !*Bytes)
			{
				return std::nullopt;
			}
			auto Read = ReadPng(**Bytes, MostFontPicturePixels);
			return Read ? std::optional(FRgbaPicture{Read->Width, Read->Height, std::move(Read->Pixels)}) : std::nullopt;
		}
	}

	const FMesCharacters& CharactersOf(EDiscEdition Edition, EDiscLanguage Language)
	{
		return Edition == EDiscEdition::Japanese ? FMesCharacters::Japanese() : Language == EDiscLanguage::Russian ? FMesCharacters::Russian() : FMesCharacters::Font();
	}

	std::shared_ptr<const FMesFontSheet> FindFontSheet(const std::filesystem::path& Folder, const FMesCharacters& Characters, const FReportLine& Report)
	{
		const std::filesystem::path Table = Folder / "font.tsv";
		const std::filesystem::path Picture = Folder / "font.png";
		std::error_code Error;
		const bool bPicture = std::filesystem::exists(Picture, Error);
		const auto TableBytes = ReadWholeFile(Table);
		if (!TableBytes)
		{
			Report(EReport::Warning, "Font sheet: cannot read " + PathText(Table));
			return nullptr;
		}
		if (!*TableBytes && !bPicture)
		{
			return nullptr;
		}
		std::optional<FRgbaPicture> Pixels;
		if (bPicture)
		{
			Pixels = ReadFontPicture(Picture);
			if (!Pixels)
			{
				Report(EReport::Warning, "Font sheet: cannot read " + PathText(Picture));
				return nullptr;
			}
		}
		const std::string_view TableText = *TableBytes ? std::string_view(reinterpret_cast<const char*>((*TableBytes)->data()), (*TableBytes)->size()) : std::string_view();
		auto Read = FMesFontSheet::Read(TableText, Pixels ? &*Pixels : nullptr, [Report](const std::string& Problem) { Report(EReport::Warning, "Font sheet: " + Problem); }, Characters);
		if (!Read)
		{
			Report(EReport::Warning, "Font sheet: " + Read.Error().Message);
			return nullptr;
		}
		Report(EReport::Note, "Font sheet found: " + std::to_string((*Read)->Glyphs().size()) + " glyphs drawn, " + std::to_string((*Read)->Scale()) + "x" +
			((*Read)->HasOutlines() ? ", with outlines of its own" : ""));
		return *Read;
	}

	std::shared_ptr<const FMessageOverrides> FindMessageOverrides(const std::filesystem::path& Folder, const FMesFontSheet* Sheet, const FMesCharacters& Characters,
		const FReportLine& Report)
	{
		auto Found = FMessageOverrides::Read(Folder, Sheet != nullptr ? Sheet->Characters() : Characters,
			[Report](const std::string& Problem) { Report(EReport::Warning, "Text overrides: " + Problem); }, Sheet != nullptr ? Sheet->Widths() : FMesGlyphWidths{});
		if (!Found)
		{
			Report(EReport::Warning, "Text overrides: " + Found.Error().Message);
			return nullptr;
		}
		if ((*Found)->Count() != 0)
		{
			Report(EReport::Note, "Text overrides found: " + std::to_string((*Found)->Count()) + " messages");
		}
		return *Found;
	}

	std::optional<FError> GiveTextMods(const FGameLibrary& Library, const std::filesystem::path& AssetsFolder, const FReportLine& Report)
	{
		const FMesCharacters& Characters = CharactersOf(Library.PlayedEdition(), Library.PlayedLanguage());
		const std::shared_ptr<const FMesFontSheet> Sheet = FindFontSheet(AssetsFolder / "font", Characters, Report);
		const std::shared_ptr<const FMessageOverrides> Messages = FindMessageOverrides(AssetsFolder / "text", Sheet.get(), Characters, Report);
		for (const EDiscRelease Release : Library.Releases())
		{
			const FIso9660& Disc = *Library.Find(Release);
			const auto Index = FGameFileIndex::ReadFrom(Disc);
			const auto Store = Index ? FDiscAssetStore::Open(AssetsFolder, std::string(DiscReleaseId(Release)), Disc.Image(), *Index) : Index.Error();
			if (!Store)
			{
				return MakeError("the assets of " + std::string(DiscReleaseId(Release)) + " cannot be used: " + Store.Error().Message);
			}
			(*Store)->SetMessages(Messages);
			(*Store)->SetFontSheet(Sheet);
			(*Store)->SetEnabled(true);
			Disc.Image().SetAssetStore(*Store);
		}
		return std::nullopt;
	}

	void SaveFontSheetPicture(const std::filesystem::path& Folder, const FRgbaPicture& Picture, const FReportLine& Report)
	{
		const std::filesystem::path File = Folder / "original" / "font.png";
		if (!WriteTexturePng(File, CanonicalTextureRoot(Folder), Picture.Pixels, Picture.Width, Picture.Height, Report))
		{
			Report(EReport::Warning, "Font sheet: cannot save " + PathText(File));
		}
	}
}
