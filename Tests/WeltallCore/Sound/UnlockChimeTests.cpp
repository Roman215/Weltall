#include "Sound/GameSound.h"
#include "Sound/UnlockChime.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cstdlib>
#include <vector>

using namespace Weltall;

TEST_CASE("The unlock's chime is heard over the game's sound from its start to its end, at its volume", "[Sound][Achievements]")
{
	FUnlockChime Chime;
	const auto Loudest = [](const std::vector<int16>& Samples)
	{
		int32 Most = 0;
		for (const int16 Sample : Samples)
		{
			Most = std::max(Most, std::abs(static_cast<int32>(Sample)));
		}
		return Most;
	};
	const std::size_t Second = static_cast<std::size_t>(IGameSound::SampleRate) * 2;
	std::vector<int16> Heard(Second, 0);
	Chime.Mix(Heard, 0x8000);
	CHECK(Loudest(Heard) == 0);
	Chime.Play();
	Chime.Mix(Heard, 0x8000);
	CHECK(Loudest(Heard) > 4000);
	CHECK(Loudest(Heard) <= 8192);
	CHECK(Heard[2000] == Heard[2001]);
	std::vector<int16> Rest(Second * 2, 0);
	Chime.Mix(Rest, 0x8000);
	CHECK(std::all_of(Rest.end() - 1000, Rest.end(), [](int16 Sample) { return Sample == 0; }));

	Chime.Play();
	std::vector<int16> Silent(Second, 0);
	Chime.Mix(Silent, 0);
	CHECK(Loudest(Silent) == 0);
	// What the game already plays at its loudest does not wrap.
	Chime.Play();
	std::vector<int16> Loud(Second, 0x7FFF);
	Chime.Mix(Loud, 0x8000);
	CHECK(*std::min_element(Loud.begin(), Loud.end()) > 0x7FFF - 8193);
}
