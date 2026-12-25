#include "Media/GameLibrary.h"

#include "Foundation/HiddenFiles.h"
#include "Foundation/PathText.h"
#include "Media/CdImage.h"
#include "Media/CueSheet.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Menu/OptionsText.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace Weltall
{
	namespace
	{
		namespace Text = OptionsText::Discs;

		std::string LowerExtension(const std::filesystem::path& Path)
		{
			std::string Extension = PathText(Path.extension());
			std::transform(Extension.begin(), Extension.end(), Extension.begin(), [](char C) { return static_cast<char>(std::tolower(static_cast<unsigned char>(C))); });
			return Extension;
		}

		bool IsSheet(const std::filesystem::path& Path)
		{
			return LowerExtension(Path) == ".cue";
		}

		bool IsDiscImage(const std::filesystem::path& Path)
		{
			const std::string Extension = LowerExtension(Path);
			return Extension == ".cue" || Extension == ".bin" || Extension == ".iso" || Extension == ".img" || Extension == ".chd";
		}

		/** Disc images of kinds the game does not read, and what to do with them. */
		struct FUnreadKind
		{
			std::string_view Extension;
			OptionsText::FWords Words;
		};

		constexpr std::array<FUnreadKind, 9> UnreadKinds{{
			{".pbp", Text::Eboot},
			{".ecm", Text::Ecm},
			{".zip", Text::Archive},
			{".7z", Text::Archive},
			{".rar", Text::Archive},
			{".mds", Text::Alcohol},
			{".mdf", Text::Alcohol},
			{".nrg", Text::Nero},
			{".cdi", Text::DiscJuggler},
		}};

		const FUnreadKind* UnreadKindOf(const std::filesystem::path& Path)
		{
			const std::string Extension = LowerExtension(Path);
			for (const FUnreadKind& Kind : UnreadKinds)
			{
				if (Kind.Extension == Extension)
				{
					return &Kind;
				}
			}
			return nullptr;
		}

		/**
		 * The files Sheet's tracks lie in added to Files, the sheet standing for them; the first of them that is not there,
		 * if one is not (a .cue copied without its .bin).
		 */
		std::optional<std::filesystem::path> AddSheetFiles(const std::filesystem::path& Sheet, std::set<std::filesystem::path>& Files)
		{
			std::optional<std::filesystem::path> Missing;
			if (const TResult<std::vector<FCueTrack>> Tracks = ReadCueSheet(Sheet))
			{
				for (const FCueTrack& Track : *Tracks)
				{
					Files.insert(Track.File.lexically_normal());
					std::error_code Error;
					if (!Missing && !std::filesystem::is_regular_file(Track.File, Error))
					{
						Missing = Track.File;
					}
				}
			}
			return Missing;
		}

		/**
		 * Whether the image holds every file of the game's disc: one still being copied, or a rip cut short, ends early.
		 * A copy sized before it is written holds zeros where it has not been yet, which in a raw image are no sector
		 * at all. The game's own file index names the files its directories do not.
		 */
		bool HoldsEveryFile(const FIso9660& Disc)
		{
			uint64 End = 0;
			for (const FIsoEntry& Entry : Disc.Entries())
			{
				End = std::max(End, static_cast<uint64>(Entry.Lba) + Entry.SectorCount());
			}
			const TResult<FPsxExecutable> Executable = ReadBootExecutable(Disc);
			const TResult<FGameFileIndex> Index = Executable ? FGameFileIndex::Read(*Executable) : TResult<FGameFileIndex>(MakeError("no program"));
			if (!Index)
			{
				return false;
			}
			for (const FIndexRecord& Record : Index->Records())
			{
				if (Record.IsFile())
				{
					End = std::max(End, Record.Lba + (static_cast<uint64>(Record.Size) + CdSector::Form1DataSize - 1) / CdSector::Form1DataSize);
				}
			}
			if (End > Disc.Image().SectorCount())
			{
				return false;
			}
			if (!Disc.Image().IsRaw() || End == 0)
			{
				return true;
			}
			const TResult<FCdSectorHeader> Last = Disc.Image().ReadHeader(static_cast<uint32>(End - 1));
			return Last && Last->Mode != 0;
		}

		/** Why a disc image the game read, File, is not one it plays. */
		FLibraryNote NotPlayed(const std::filesystem::path& File, const FIso9660& Disc)
		{
			const TResult<std::string> Boot = FindBootExecutable(Disc);
			if (!Boot)
			{
				return {File, Text::NotPlayStation};
			}
			if (*Boot == "SLUS_006.64" || *Boot == "SLUS_006.69" || *Boot == "XENOGEAR.EXE")
			{
				return {File, Text::ChangedUsa};
			}
			if (*Boot == "SLPS_011.60" || *Boot == "SLPS_011.61")
			{
				return {File, Text::ChangedJapanese};
			}
			return {File, Text::AnotherGame, {*Boot}};
		}

		std::string Filled(std::string_view Words, const std::vector<std::string>& Values)
		{
			std::string Note(Words);
			for (const std::string& Value : Values)
			{
				Note = OptionsText::Fill(Note, {Value});
			}
			return Note;
		}
	}

	std::string FLibraryNote::Text() const
	{
		return Filled(Words, Values);
	}

	std::string FLibraryNote::InEnglish() const
	{
		return Filled(Words.English, Values);
	}

	std::filesystem::path ChosenDiscFolder(std::string_view Setting)
	{
		constexpr std::string_view Blanks = " \t\r";
		std::string_view Text = Setting.substr(std::min(Setting.find_first_not_of(Blanks), Setting.size()));
		Text = Text.substr(0, Text.find_last_not_of(Blanks) + 1);
		if (Text.size() >= 2 && Text.front() == '"' && Text.back() == '"')
		{
			Text = Text.substr(1, Text.size() - 2);
		}
		if (Text.empty())
		{
			return {};
		}
		const std::filesystem::path Path(std::u8string(Text.begin(), Text.end()));
		std::error_code Error;
		const bool bFolder = std::filesystem::is_directory(Path, Error);
		return !bFolder && (std::filesystem::is_regular_file(Path, Error) || IsDiscImage(Path)) ? Path.parent_path() : Path;
	}

	FGameLibrary FGameLibrary::Scan(const std::filesystem::path& Folder)
	{
		return Scan(std::span<const std::filesystem::path>(&Folder, 1));
	}

	FGameLibrary FGameLibrary::Scan(std::span<const std::filesystem::path> Folders)
	{
		FGameLibrary Library;
		// Each file with the folder it was first found in, the earlier folders' copies played before the later ones'.
		std::vector<std::pair<std::size_t, std::filesystem::path>> Candidates;
		std::set<std::filesystem::path> Seen;
		for (std::size_t Index = 0; Index < Folders.size(); ++Index)
		{
			std::error_code Error;
			for (auto Entry = std::filesystem::recursive_directory_iterator(Folders[Index], std::filesystem::directory_options::skip_permission_denied, Error);
				 !Error && Entry != std::filesystem::recursive_directory_iterator(); Entry.increment(Error))
			{
				if (IsHiddenFile(Entry->path()))
				{
					Entry.disable_recursion_pending();
					continue;
				}
				if (!Entry->is_regular_file(Error) || !Seen.insert(std::filesystem::absolute(Entry->path(), Error).lexically_normal()).second)
				{
					continue;
				}
				if (IsDiscImage(Entry->path()))
				{
					Candidates.emplace_back(Index, Entry->path());
				}
				else if (const FUnreadKind* Kind = UnreadKindOf(Entry->path()))
				{
					Library.LibraryNotes.push_back({Entry->path(), Kind->Words});
				}
			}
		}
		// Sheets first: a disc is opened through its sheet, and the files the sheet names are not opened again.
		std::sort(Candidates.begin(), Candidates.end(), [](const auto& A, const auto& B) {
			if (IsSheet(A.second) != IsSheet(B.second))
			{
				return IsSheet(A.second);
			}
			return A.first != B.first ? A.first < B.first : A.second < B.second;
		});

		std::set<std::filesystem::path> SheetFiles;
		for (const auto& Candidate : Candidates)
		{
			const std::filesystem::path& Path = Candidate.second;
			if (IsSheet(Path))
			{
				if (const std::optional<std::filesystem::path> Missing = AddSheetFiles(Path, SheetFiles))
				{
					Library.LibraryNotes.push_back({Path, Text::MissingTrack, {PathText(Missing->filename())}});
					continue;
				}
			}
			else if (SheetFiles.contains(Path.lexically_normal()))
			{
				continue;
			}
			auto Image = FCdImage::Open(Path);
			if (!Image)
			{
				Library.LibraryNotes.push_back({Path, Text::UnreadableImage, {Image.Error().Message}});
				continue;
			}
			const bool bCooked = !Image->IsRaw();
			auto Disc = FIso9660::Open(std::move(*Image));
			if (!Disc)
			{
				Library.LibraryNotes.push_back({Path, Text::NotADisc});
				continue;
			}
			const TResult<FDiscIdentity> Identity = IdentifyDisc(*Disc);
			if (!Identity)
			{
				Library.LibraryNotes.push_back(NotPlayed(Path, *Disc));
				continue;
			}
			const EDiscLanguage Own = IsJapaneseRelease(Identity->Release) ? EDiscLanguage::Japanese : EDiscLanguage::English;
			const EDiscLanguage Language = Identity->bPatched && Own == EDiscLanguage::English ? LanguageOfText(*Disc) : Own;
			// Of a release's discs in one language a patched one (a mod's) plays in place of the original; of two alike, the first found.
			std::vector<FFound>& Alike = Library.Discs[Identity->Release];
			const auto Existing = std::find_if(Alike.begin(), Alike.end(), [Language](const FFound& Found) { return Found.Language == Language; });
			if (Existing != Alike.end() && (!Identity->bPatched || Existing->bPatched))
			{
				if (!Identity->bPatched && Existing->bPatched)
				{
					Library.LibraryNotes.push_back({Path, Text::ReplacedByPatch});
				}
				continue;
			}
			if (!HoldsEveryFile(*Disc))
			{
				Library.LibraryNotes.push_back({Path, Text::CutShort});
				continue;
			}
			if (Existing != Alike.end())
			{
				Library.LibraryNotes.push_back({Existing->File, Text::ReplacedByPatch});
				Alike.erase(Existing);
			}
			if (Identity->bPatched)
			{
				Library.LibraryNotes.push_back({Path, Text::Patched, {std::to_string(Identity->DiscNumber)}, true});
			}
			if (bCooked)
			{
				Library.LibraryNotes.push_back({Path, Text::NoMovieSound, {}, true});
			}
			Alike.push_back({std::make_unique<FIso9660>(std::move(*Disc)), Path, Identity->bPatched, Language});
		}
		std::erase_if(Library.Discs, [](const auto& Release) { return Release.second.empty(); });
		return Library;
	}

	const FGameLibrary::FFound* FGameLibrary::FindIn(EDiscRelease Release, EDiscLanguage InLanguage) const
	{
		const auto Alike = Discs.find(Release);
		if (Alike == Discs.end())
		{
			return nullptr;
		}
		const FFound* Best = nullptr;
		for (const FFound& Found : Alike->second)
		{
			if (Found.Language == InLanguage)
			{
				return &Found;
			}
			Best = Best == nullptr || (Found.bPatched && !Best->bPatched) ? &Found : Best;
		}
		return Best;
	}

	const FGameLibrary::FFound* FGameLibrary::FindIn(EDiscEdition Edition, int32 Number, EDiscLanguage InLanguage) const
	{
		if (Edition == EDiscEdition::Japanese)
		{
			return FindIn(Number == 1 ? EDiscRelease::JapanDisc1 : EDiscRelease::JapanDisc2, InLanguage);
		}
		const FFound* Usa = FindIn(Number == 1 ? EDiscRelease::UsaDisc1 : EDiscRelease::UsaDisc2, InLanguage);
		const FFound* Undub = FindIn(Number == 1 ? EDiscRelease::UndubDisc1 : EDiscRelease::UndubDisc2, InLanguage);
		if (Usa == nullptr || Undub == nullptr)
		{
			return Usa != nullptr ? Usa : Undub;
		}
		// The one in the language, then the patched one, so that a translation's text is played whichever voices it carries.
		const auto Rank = [InLanguage](const FFound& Found) { return (Found.Language == InLanguage ? 2 : 0) + (Found.bPatched ? 1 : 0); };
		return Rank(*Undub) > Rank(*Usa) ? Undub : Usa;
	}

	const FIso9660* FGameLibrary::Find(EDiscRelease Release) const
	{
		const FFound* Found = FindIn(Release, PlayedLanguage());
		return Found != nullptr ? Found->Disc.get() : nullptr;
	}

	const FIso9660* FGameLibrary::PlayableDisc(int32 Number) const
	{
		if (Number != 1 && Number != 2)
		{
			return nullptr;
		}
		const FFound* Found = FindIn(PlayedEdition(), Number, PlayedLanguage());
		return Found != nullptr ? Found->Disc.get() : nullptr;
	}

	std::vector<EDiscLanguage> FGameLibrary::Languages() const
	{
		std::set<EDiscLanguage> Held;
		for (const auto& [Release, Alike] : Discs)
		{
			for (const FFound& Found : Alike)
			{
				Held.insert(Found.Language);
			}
		}
		return {Held.begin(), Held.end()};
	}

	EDiscLanguage FGameLibrary::PlayedLanguage() const
	{
		const std::vector<EDiscLanguage> Held = Languages();
		if (std::find(Held.begin(), Held.end(), Language) != Held.end())
		{
			return Language;
		}
		for (const EDiscEdition Edition : {EDiscEdition::Usa, EDiscEdition::Japanese})
		{
			for (const int32 Number : {1, 2})
			{
				if (const FFound* Found = FindIn(Edition, Number, EDiscLanguage::Automatic))
				{
					return Found->Language;
				}
			}
		}
		return EDiscLanguage::Automatic;
	}

	EDiscEdition FGameLibrary::PlayedEdition() const
	{
		return PlayedLanguage() == EDiscLanguage::Japanese ? EDiscEdition::Japanese : EDiscEdition::Usa;
	}

	std::filesystem::path FGameLibrary::FileOf(EDiscRelease Release) const
	{
		const FFound* Found = FindIn(Release, PlayedLanguage());
		return Found != nullptr ? Found->File : std::filesystem::path();
	}

	std::vector<EDiscRelease> FGameLibrary::Releases() const
	{
		std::vector<EDiscRelease> Result;
		for (const auto& [Release, Alike] : Discs)
		{
			Result.push_back(Release);
		}
		return Result;
	}

	void FGameLibrary::Adopt(FGameLibrary&& Newer)
	{
		Language = Language == EDiscLanguage::Automatic ? PlayedLanguage() : Language;
		for (auto& [Release, Found] : Newer.Discs)
		{
			std::vector<FFound>& Own = Discs[Release];
			for (FFound& Disc : Found)
			{
				if (std::none_of(Own.begin(), Own.end(), [&Disc](const FFound& Held) { return Held.Language == Disc.Language; }))
				{
					Own.push_back(std::move(Disc));
				}
			}
		}
		LibraryNotes = std::move(Newer.LibraryNotes);
	}
}
