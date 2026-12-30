#include "Game/BattleSpeed.h"

#include <algorithm>
#include <array>

namespace Weltall
{
	namespace
	{
		struct FSpeed
		{
			int32 Rate;
			std::string_view Name;
		};

		constexpr std::array<FSpeed, BattleSpeedCount> Speeds{{{1, ""}, {2, "2x"}, {4, "4x"}}};
	}

	int32 BattleSpeedRate(EBattleSpeed Speed)
	{
		return Speeds[static_cast<std::size_t>(Speed)].Rate;
	}

	std::string_view BattleSpeedName(EBattleSpeed Speed)
	{
		return Speeds[static_cast<std::size_t>(Speed)].Name;
	}

	EBattleSpeed StepBattleSpeed(EBattleSpeed Speed, int32 Steps, bool bRound)
	{
		const int32 Stepped = static_cast<int32>(Speed) + Steps;
		if (bRound)
		{
			return static_cast<EBattleSpeed>((Stepped % BattleSpeedCount + BattleSpeedCount) % BattleSpeedCount);
		}
		return static_cast<EBattleSpeed>(std::clamp(Stepped, 0, BattleSpeedCount - 1));
	}

	EBattleSpeed StepBattleSpeed(EBattleSpeed Speed, FPadState Pressed)
	{
		const int32 Faster = (Pressed.Buttons & FPadState::Bit(EPadButton::R1)) != 0 ? 1 : 0;
		const int32 Slower = (Pressed.Buttons & FPadState::Bit(EPadButton::L1)) != 0 ? 1 : 0;
		return StepBattleSpeed(Speed, Faster - Slower, false);
	}
}
