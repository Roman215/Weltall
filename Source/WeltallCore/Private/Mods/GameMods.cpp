#include "Mods/GameMods.h"

#include "Battle/BattleTables.h"
#include "Foundation/FolderNames.h"
#include "Media/DiscIdentification.h"
#include "Media/GameFileIndex.h"
#include "Media/GameLibrary.h"
#include "Media/GameMovies.h"
#include "Media/PsxExecutable.h"

#include <algorithm>
#include <array>

namespace Weltall
{
	namespace
	{
		/** The movies' sectors, which a movie patch writes into, from the first's to the last's end. */
		std::pair<uint32, uint32> MovieSectors(const FGameFileIndex& Index)
		{
			std::pair<uint32, uint32> Sectors{0, 0};
			for (int32 Number = 0; const auto Movie = FindMovie(Index, Number); ++Number)
			{
				Sectors.first = Number == 0 ? Movie->FirstLba : std::min(Sectors.first, Movie->FirstLba);
				Sectors.second = std::max(Sectors.second, Movie->FirstLba + Movie->SectorCount);
			}
			return Sectors;
		}

		/** The names and the battle's commands (1/7 and 12/3), by the first disc's records. */
		constexpr std::array IdsRecords = {29, 2614};

		/** Whether the disc's own Fei becomes the System ID mod's Id, whose names and commands are in IdsRecords' files. */
		bool HasIdsFighter(const FCdImage& Image, const FGameFileIndex& Index)
		{
			const TResult<FBattleTables> Tables = FBattleTables::Load(Image, Index);
			return Tables && Tables->IdsFighter() != nullptr;
		}

		/**
		 * The Italian translation's variant over a disc of the USA release's program: its files by record, and its
		 * executable with the disc's own index, since each file is read at the disc's own record.
		 */
		std::optional<FError> ApplyItalian(const FIso9660& Disc, int32 Number, const FItalianPatch& Patch, const FItalianOptions& Options)
		{
			const TResult<FDiscIdentity> Identity = IdentifyDisc(Disc);
			if (!Identity || !Identity->bUsaProgram)
			{
				return std::nullopt;
			}
			const TResult<FPsxExecutable> Own = ReadBootExecutable(Disc);
			if (!Own)
			{
				return Own.Error();
			}
			const TResult<FGameFileIndex> Index = FGameFileIndex::Read(*Own);
			if (!Index)
			{
				return Index.Error();
			}
			TResult<std::vector<uint8>> Variant = Patch.Executable(Options, Number);
			if (!Variant)
			{
				return Variant.Error();
			}
			const TResult<FPsxExecutable> Parsed = FPsxExecutable::Parse(*Variant);
			const std::span<const uint8> OwnIndex = Own->Read(FGameFileIndex::IndexAddress, FGameFileIndex::IndexBytes);
			if (!Parsed || !Parsed->Contains(FGameFileIndex::IndexAddress, FGameFileIndex::IndexBytes) || OwnIndex.empty())
			{
				return MakeError("the Italian translation's executable for disc " + std::to_string(Number) + " holds no file index");
			}
			std::copy(OwnIndex.begin(), OwnIndex.end(), Variant->begin() + FPsxExecutable::HeaderSize + (FGameFileIndex::IndexAddress - Parsed->LoadAddress()));
			std::vector<FModFile> Files = Patch.Files(Options, Number);
			FModFile Executable;
			Executable.Record = FItalianPatch::ExecutableRecord;
			Executable.Bytes = std::make_shared<const std::vector<uint8>>(std::move(*Variant));
			Files.push_back(std::move(Executable));
			const TResult<std::shared_ptr<const FDiscRawPatch>> Movies = Patch.OpenMovies(Number, Options.Movies);
			if (!Movies)
			{
				return Movies.Error();
			}
			Disc.Image().SetModFiles(FDiscModFiles::Make(*Index, Number, Files));
			// The movie patches are of whole raw sectors: an image of 2048-byte sectors keeps its own (silent) movies.
			if (*Movies && (*Movies)->Fits(Disc.Image()))
			{
				const std::pair<uint32, uint32> Sectors = MovieSectors(*Index);
				Disc.Image().SetRawPatch(*Movies, Sectors.first, Sectors.second);
			}
			return std::nullopt;
		}
	}

	FFoundMods FindMods(const std::filesystem::path& Folder)
	{
		return {FPerfectWorksRelease::Find(FolderIgnoringCase(Folder, "PerfectWorks")), FItalianPatch::Find(Folder)};
	}

	std::optional<FError> ApplyMods(const FGameLibrary& Library, const FFoundMods& Mods, const FPerfectWorksOptions& Options, const FItalianOptions& Italian)
	{
		for (const EDiscRelease Release : Library.Releases())
		{
			if (IsJapaneseRelease(Release))
			{
				continue;
			}
			const FIso9660* Disc = Library.Find(Release);
			const int32 Number = DiscNumberOfRelease(Release);
			Disc->Image().SetModFiles(nullptr);
			Disc->Image().SetRawPatch(nullptr);
			if (Mods.Italian && Italian.bEnabled)
			{
				if (std::optional<FError> Error = ApplyItalian(*Disc, Number, *Mods.Italian, Italian))
				{
					return Error;
				}
				continue;
			}
			if (!Mods.PerfectWorks || !Options.bEnabled)
			{
				continue;
			}
			const auto Executable = ReadBootExecutable(*Disc);
			if (!Executable)
			{
				return Executable.Error();
			}
			const auto Index = FGameFileIndex::Read(*Executable);
			if (!Index)
			{
				return Index.Error();
			}
			std::vector<FModFile> Files = Mods.PerfectWorks->Files(Options, Number);
			// The rebalanced party's rules need its own commands; FBattleTables::Load finds Id beneath them.
			if (!Mods.PerfectWorks->UsesRebalancedParty(Options) && HasIdsFighter(Disc->Image(), *Index))
			{
				std::erase_if(Files, [](const FModFile& File) { return std::ranges::find(IdsRecords, File.Record) != IdsRecords.end(); });
			}
			Disc->Image().SetModFiles(FDiscModFiles::Make(*Index, Number, Files, Mods.PerfectWorks->Changes(Options, Files)));
		}
		return std::nullopt;
	}
}
