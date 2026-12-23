#include "Formats/StrBitstream.h"
#include "Media/GameFileIndex.h"
#include "Media/GameMovies.h"
#include "Media/MovieStream.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <optional>
#include <vector>

using namespace Weltall;

namespace
{
	int32 MovieCount(EDiscRelease Release)
	{
		return Release == EDiscRelease::UsaDisc1 ? 17 : 12;
	}

	/** The frames a disc's movie streams whole, in order, each one's picture expanded. */
	std::vector<uint32> FramesOf(const FIso9660& Disc, int32 Movie)
	{
		const auto Executable = ReadBootExecutable(Disc);
		REQUIRE(Executable);
		const auto Index = FGameFileIndex::Read(*Executable);
		REQUIRE(Index);
		const std::optional<FMovieLocation> Location = FindMovie(*Index, Movie);
		if (!Location)
		{
			return {};
		}
		FMovieStream Stream(Disc.Image(), Location->FirstLba, Location->SectorCount);
		std::vector<int16> Sound;
		std::vector<uint32> Frames;
		for (;;)
		{
			auto Frame = Stream.NextFrame(Sound);
			REQUIRE(Frame);
			if (!Frame->has_value())
			{
				return Frames;
			}
			INFO("frame " << (*Frame)->FrameNumber);
			REQUIRE(DecodeStrBitstream((*Frame)->Bitstream, (*Frame)->Width, (*Frame)->Height));
			Frames.push_back((*Frame)->FrameNumber);
		}
	}
}

TEST_CASE("A mod's patched discs stream every movie as far as the release's own", "[Media][Content]")
{
	for (const EDiscRelease Release : {EDiscRelease::UsaDisc1, EDiscRelease::UsaDisc2})
	{
		REQUIRE_MODDED_DISC(Modded, Release);
		REQUIRE_DISC(Original, Release);
		for (int32 Movie = 0; Movie < MovieCount(Release); ++Movie)
		{
			INFO(DiscReleaseId(Release) << " movie " << Movie);
			CHECK(FramesOf(*Modded, Movie) == FramesOf(*Original, Movie));
		}
	}
}
