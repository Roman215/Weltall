#include "Game/GameBalance.h"

#include <algorithm>
#include <limits>

namespace Weltall
{
	uint32 RewardAt(uint32 Amount, ERewardRate Rate)
	{
		uint64 Quarters = 4;
		switch (Rate)
		{
		case ERewardRate::None:
			return 0;
		case ERewardRate::Quarter:
			Quarters = 1;
			break;
		case ERewardRate::Half:
			Quarters = 2;
			break;
		case ERewardRate::ThreeQuarters:
			Quarters = 3;
			break;
		case ERewardRate::Original:
			return Amount;
		case ERewardRate::OneAndAHalf:
			Quarters = 6;
			break;
		case ERewardRate::Double:
			Quarters = 8;
			break;
		case ERewardRate::Triple:
			Quarters = 12;
			break;
		case ERewardRate::Quadruple:
			Quarters = 16;
			break;
		}
		return static_cast<uint32>(std::min<uint64>(uint64{Amount} * Quarters / 4, std::numeric_limits<uint32>::max()));
	}

	int32 EncounterPeriodAt(int32 Period, EEncounterRate Rate)
	{
		switch (Rate)
		{
		case EEncounterRate::Quarter:
			return Period * 4;
		case EEncounterRate::Half:
			return Period * 2;
		case EEncounterRate::Double:
			return std::max(Period / 2, 1);
		case EEncounterRate::None:
		case EEncounterRate::Original:
			break;
		}
		return Period;
	}
}
