#include "Host/GameDiscs.h"

#include "Foundation/PathText.h"

#include <array>
#include <utility>

namespace Weltall
{
	FGameDiscs::FGameDiscs(std::filesystem::path InGames, std::filesystem::path InProgram, std::string DiscFolder, FReportLine InReport, EDiscLanguage Language)
		: GamesFolder(std::move(InGames)), Program(std::move(InProgram)), Setting(std::move(DiscFolder)), Report(std::move(InReport))
	{
		Scanned = Chosen();
		Discs = Scan();
		Discs.SetLanguage(Language);
		ReportFound();
	}

	std::filesystem::path FGameDiscs::Chosen() const
	{
		const std::filesystem::path Folder = ChosenDiscFolder(Setting);
		return Folder.empty() ? Folder : (Program / Folder).lexically_normal();
	}

	void FGameDiscs::FollowDiscFolder(const std::string& DiscFolder)
	{
		Setting = DiscFolder;
		if (Chosen() != Scanned)
		{
			Rescan();
		}
	}

	void FGameDiscs::Rescan()
	{
		const std::size_t Before = Discs.Releases().size();
		const std::size_t LanguagesBefore = Discs.Languages().size();
		const std::filesystem::path Folder = Chosen();
		const bool bNewFolder = Folder != Scanned;
		Scanned = Folder;
		Discs.Adopt(Scan());
		if (Discs.Releases().size() != Before || Discs.Languages().size() != LanguagesBefore || bNewFolder)
		{
			ReportFound();
		}
	}

	const FIso9660* FGameDiscs::StartDisc() const
	{
		const FIso9660* First = Discs.PlayableDisc(1);
		return First != nullptr ? First : Discs.PlayableDisc(2);
	}

	const FIso9660* FGameDiscs::OtherDisc() const
	{
		return Discs.PlayableDisc(1) != nullptr ? Discs.PlayableDisc(2) : nullptr;
	}

	FGameLibrary FGameDiscs::Scan() const
	{
		if (Scanned.empty())
		{
			return FGameLibrary::Scan(GamesFolder);
		}
		const std::array<std::filesystem::path, 2> Folders{GamesFolder, Scanned};
		return FGameLibrary::Scan(Folders);
	}

	void FGameDiscs::ReportFound() const
	{
		if (!Report)
		{
			return;
		}
		Report(EReport::Note, "Found " + std::to_string(Discs.Releases().size()) + " of the game's discs in " + PathText(GamesFolder)
			+ (Scanned.empty() ? std::string() : " and " + PathText(Scanned)));
		for (const FLibraryNote& Note : Discs.Notes())
		{
			Report(EReport::Warning, PathText(Note.File) + ": " + Note.InEnglish());
		}
	}
}
