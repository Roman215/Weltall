#include "Textures/TextureExport.h"

#include "Foundation/AssetKey.h"
#include "Foundation/PathText.h"
#include "Game/DiscTextureCatalogue.h"
#include "Graphics/TextureSheet.h"
#include "Textures/TextureFiles.h"
#include "Textures/TexturePngFiles.h"

#include <future>
#include <map>
#include <vector>

namespace Weltall
{
	namespace
	{
		std::string PictureFileName(uint64 Key)
		{
			return AssetKeyName(Key) + ".png";
		}
	}

	FTextureExport::FTextureExport(const FIso9660& InDisc, const FGameFileIndex& InIndex, const std::filesystem::path& TexturesFolder, FReportLine InReport)
		: Disc(InDisc), Index(InIndex), Originals(TexturesFolder / TextureOriginalsFolder), Root(CanonicalTextureRoot(TexturesFolder)), Report(std::move(InReport))
	{
		Disc.Image().UseDiscAlone();
		Catalogue = std::make_unique<FDiscTextureCatalogue>(Disc.Image(), Index);
	}

	FTextureExport::~FTextureExport() = default;

	TResult<std::unique_ptr<FTextureExport>> FTextureExport::Open(const FIso9660& Disc, const FGameFileIndex& Index, const std::filesystem::path& TexturesFolder,
		FReportLine Report)
	{
		if (!MakeTextureFolder(TexturesFolder / TextureOriginalsFolder))
		{
			return MakeError("Cannot create the texture export's folder.");
		}
		std::unique_ptr<FTextureExport> Export(new FTextureExport(Disc, Index, TexturesFolder, std::move(Report)));
		if (Export->Root.empty())
		{
			return MakeError("Cannot resolve the texture folder.");
		}
		return Export;
	}

	std::size_t FTextureExport::CompletedItems() const
	{
		return Catalogue->CompletedItems();
	}

	std::size_t FTextureExport::TotalItems() const
	{
		return Catalogue->TotalItems();
	}

	TResult<bool> FTextureExport::Step()
	{
		if (bDone)
		{
			return true;
		}
		if (Catalogue->IsComplete())
		{
			if (!WriteIndex())
			{
				return MakeError("Cannot write the texture index.");
			}
			bDone = true;
			return true;
		}
		const std::size_t Item = Catalogue->CompletedItems();
		const std::size_t PlacesBefore = Catalogue->Places().size();
		const auto Pictures = Catalogue->Step();
		if (!Pictures)
		{
			Report(EReport::Warning, "Texture export passes over " + Pictures.Error().Message);
			return false;
		}
		// Most of the disc's files hold no picture: they get no folder.
		if (Pictures->empty() && Catalogue->Places().size() == PlacesBefore)
		{
			return false;
		}
		const std::filesystem::path Folder = FolderOf(Item);
		if (!MakeTextureFolder(Folder) || !IsSafeTexturePath(Folder, Root))
		{
			return MakeError("Cannot use the texture folder of " + Catalogue->FolderOf(Item) + ".");
		}
		std::vector<const FDiscTexture*> Alone;
		std::map<std::string, std::vector<FTextureSheetPicture>> Sheets;
		for (const FDiscTexture& Picture : *Pictures)
		{
			if (Picture.Sheet.empty())
			{
				Alone.push_back(&Picture);
			}
			else
			{
				Sheets[Picture.Sheet].push_back({Picture.Key, &Picture.Image});
			}
		}
		std::vector<std::future<bool>> Writes;
		for (const FDiscTexture* const Picture : Alone)
		{
			Writes.push_back(Writers.Start([this, &Folder, Picture]()
			{
				const std::filesystem::path File = Folder / PictureFileName(Picture->Key);
				std::error_code Error;
				return std::filesystem::exists(File, Error) || WriteTexturePng(File, Root, Picture->Image.Pixels, Picture->Image.Width, Picture->Image.Height, Report, true);
			}));
		}
		for (const auto& [Sheet, SheetCells] : Sheets)
		{
			Writes.push_back(Writers.Start([this, &Folder, &Name = Sheet, &Cells = SheetCells]() { return WriteSheet(Folder, Name, Cells); }));
		}
		bool bWritten = true;
		for (std::future<bool>& Write : Writes)
		{
			bWritten = Write.get() && bWritten;
		}
		if (!bWritten)
		{
			return MakeError("Cannot write the textures of " + Catalogue->FolderOf(Item) + ".");
		}
		for (const FDiscTexture* const Picture : Alone)
		{
			FirstItems.insert_or_assign(Picture->Key, Item);
		}
		// A picture an earlier item saved is linked into this item's folder too, where the disk can: each folder then holds every picture its item draws.
		// A link is a new name in the folder checked above.
		for (std::size_t Place = PlacesBefore; Place < Catalogue->Places().size(); ++Place)
		{
			const uint64 Key = Catalogue->Places()[Place].Key;
			const auto First = FirstItems.find(Key);
			if (First != FirstItems.end() && First->second != Item)
			{
				std::error_code Error;
				std::filesystem::create_hard_link(FolderOf(First->second) / PictureFileName(Key), Folder / PictureFileName(Key), Error);
			}
		}
		return false;
	}

	bool FTextureExport::WriteSheet(const std::filesystem::path& Folder, const std::string& Name, std::span<const FTextureSheetPicture> Pictures) const
	{
		const std::filesystem::path Png = Folder / (Name + ".png");
		std::error_code Error;
		if (std::filesystem::exists(Png, Error))
		{
			return true;
		}
		const FTextureSheetLayout Layout = LayOutTextureSheet(Pictures);
		const FImageRgba8 Sheet = DrawTextureSheet(Layout, Pictures);
		return WriteTextureList(Folder / (Name + ".tsv"), Root, WriteTextureSheetLayout(Layout)) &&
			WriteTexturePng(Png, Root, Sheet.Pixels, Sheet.Width, Sheet.Height, Report, true);
	}

	std::filesystem::path FTextureExport::FolderOf(std::size_t Item) const
	{
		return Originals / TextPath(Catalogue->FolderOf(Item));
	}

	bool FTextureExport::WriteIndex() const
	{
		std::string Text = "key\twidth\theight\tfolder\n";
		for (const FDiscTexturePlace& Place : Catalogue->Places())
		{
			Text += AssetKeyName(Place.Key) + "\t" + std::to_string(Place.Width) + "\t" + std::to_string(Place.Height) + "\t" + Catalogue->FolderOf(Place.Item) + "\n";
		}
		return WriteTextureList(Originals / IndexName, Root, Text);
	}
}
