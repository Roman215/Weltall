#include "Media/GameMovies.h"

#include <algorithm>
#include <limits>

namespace Weltall
{
	namespace
	{
		/** The directory whose first record heads the movie group (both discs of the USA release). */
		constexpr int32 MovieDirectory = 25;
		/** A movie's recorded size is its sectors times the bytes of a raw sector after its header. */
		constexpr uint32 MovieSectorBytes = 2336;

		/**
		 * The game streams a movie to the frame it wants, whatever its record's size, so a patcher that wrote another file's
		 * size there goes unnoticed on a console. No movie has such a size; it then runs to the next file, as all of them do.
		 */
		uint32 SectorsOf(const FGameFileIndex& Index, const FIndexRecord& Movie)
		{
			const uint32 Size = static_cast<uint32>(Movie.Size);
			if (Size % MovieSectorBytes == 0)
			{
				return Size / MovieSectorBytes;
			}
			uint32 Next = std::numeric_limits<uint32>::max();
			for (const FIndexRecord& Record : Index.Records())
			{
				Next = Record.Lba > Movie.Lba ? std::min(Next, Record.Lba) : Next;
			}
			return Next == std::numeric_limits<uint32>::max() ? Size / MovieSectorBytes : Next - Movie.Lba;
		}
	}

	std::optional<FMovieLocation> FindMovie(const FGameFileIndex& Index, int32 Number)
	{
		const FIndexRecord* Group = Index.Find(MovieDirectory, 1);
		if (Group == nullptr || Group->IsFile() || Number < 0 || Number >= -Group->Size)
		{
			return std::nullopt;
		}
		// File 1 is the group's header, so movie n is file n + 2.
		const FIndexRecord* Movie = Index.Find(MovieDirectory, Number + 2);
		if (Movie == nullptr || !Movie->IsFile())
		{
			return std::nullopt;
		}
		return FMovieLocation{Movie->Lba, SectorsOf(Index, *Movie)};
	}
}
