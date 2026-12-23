#include "Sound/FieldSongTable.h"

#include "Media/ProgramFiles.h"

#include <array>

namespace Weltall
{
	namespace
	{
		/** Where a release's Field program keeps the table: the offset once unpacked, the songs. */
		struct FSongTableLayout
		{
			EDiscRelease Release;
			std::size_t Offset;
			std::size_t Songs;
		};

		constexpr std::array<FSongTableLayout, 2> Layouts{{
			{EDiscRelease::UsaDisc1, 0x3E4DC, 73},
			{EDiscRelease::UsaDisc2, 0x3E4DC, 73},
		}};
	}

	TResult<FFieldSongTable> FFieldSongTable::Read(const FCdImage& Image, const FGameFileIndex& Index, EDiscRelease Release)
	{
		const FSongTableLayout* Layout = nullptr;
		for (const FSongTableLayout& Candidate : Layouts)
		{
			if (Candidate.Release == GameplayRelease(Release))
			{
				Layout = &Candidate;
			}
		}
		if (Layout == nullptr)
		{
			return MakeError("no song table is known for this release");
		}
		const TResult<std::vector<uint8>> Program = ReadProgramFile(Image, Index, EProgramFile::Field);
		if (!Program)
		{
			return Program.Error();
		}
		if (Program->size() < Layout->Offset + Layout->Songs * 2)
		{
			return MakeError("the Field program is too short to hold its song table");
		}
		FFieldSongTable Table;
		for (std::size_t Song = 0; Song < Layout->Songs; ++Song)
		{
			Table.Songs.push_back({(*Program)[Layout->Offset + Song * 2], (*Program)[Layout->Offset + Song * 2 + 1]});
		}
		return Table;
	}
}
