#include "Sound/UnlockChime.h"

#include "Sound/GameSound.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace Weltall
{
	namespace
	{
		constexpr double Seconds = 1.6;
		/** Over the attack a note rises to its full strength, so that it does not click. */
		constexpr double AttackSeconds = 0.004;

		struct FNote
		{
			double Start;
			double Frequency;
			double Strength;
		};

		/** B5, then E6 a moment after it. */
		constexpr std::array<FNote, 2> Notes{{{0.0, 987.77, 0.75}, {0.11, 1318.51, 1.0}}};

		/** A bell's partials: how many times the note's frequency, how strong, and how fast each fades. */
		struct FPartial
		{
			double Ratio;
			double Strength;
			double Fade;
		};

		constexpr std::array<FPartial, 4> Partials{{{1.0, 1.0, 3.6}, {2.0, 0.42, 5.5}, {3.01, 0.17, 8.0}, {5.43, 0.07, 14.0}}};

		/** Both channels alike, its loudest sample a quarter of the range. */
		std::vector<int16> MakeChime()
		{
			constexpr double Peak = 8192.0;
			std::vector<double> Made(static_cast<std::size_t>(Seconds * IGameSound::SampleRate), 0.0);
			double Loudest = 0.0;
			for (std::size_t Frame = 0; Frame < Made.size(); ++Frame)
			{
				const double Time = static_cast<double>(Frame) / IGameSound::SampleRate;
				for (const FNote& Note : Notes)
				{
					const double Since = Time - Note.Start;
					if (Since < 0.0)
					{
						continue;
					}
					const double Attack = std::min(Since / AttackSeconds, 1.0);
					for (const FPartial& Partial : Partials)
					{
						Made[Frame] += Note.Strength * Attack * Partial.Strength * std::exp(-Partial.Fade * Since)
							* std::sin(2.0 * std::numbers::pi * Note.Frequency * Partial.Ratio * Since);
					}
				}
				// The end fades out whole.
				Made[Frame] *= std::min((Seconds - Time) / 0.2, 1.0);
				Loudest = std::max(Loudest, std::abs(Made[Frame]));
			}
			std::vector<int16> Samples;
			Samples.reserve(Made.size());
			for (const double Sample : Made)
			{
				Samples.push_back(static_cast<int16>(std::lround(Sample * Peak / Loudest)));
			}
			return Samples;
		}

		const std::vector<int16>& Chime()
		{
			static const std::vector<int16> Samples = MakeChime();
			return Samples;
		}
	}

	void FUnlockChime::Play()
	{
		// Made here, on the first unlock, not on the thread that must not wait.
		Chime();
		bStarts.store(true, std::memory_order_release);
	}

	void FUnlockChime::Mix(std::span<int16> Stereo, int32 Gain)
	{
		if (bStarts.exchange(false, std::memory_order_acquire))
		{
			Next = 0;
		}
		if (Next == static_cast<std::size_t>(-1))
		{
			return;
		}
		const std::vector<int16>& Samples = Chime();
		for (std::size_t Frame = 0; Frame < Stereo.size() / 2 && Next < Samples.size(); ++Frame, ++Next)
		{
			const int32 Sample = Samples[Next] * Gain >> 15;
			for (std::size_t Side = 0; Side < 2; ++Side)
			{
				int16& Heard = Stereo[Frame * 2 + Side];
				Heard = static_cast<int16>(std::clamp(Heard + Sample, -0x8000, 0x7FFF));
			}
		}
	}
}
