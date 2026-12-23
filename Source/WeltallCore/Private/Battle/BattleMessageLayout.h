#pragma once

#include "Battle/BattleEventState.h"
#include "Foundation/Sha1.h"

namespace Weltall
{
	/** The window measurements used by the battle event program that accompanies the scripts. */
	inline EBattleMessageLayout BattleMessageLayoutForProgram(std::span<const uint8> Program)
	{
		const std::string Hash = FSha1::ToHex(FSha1::Hash(Program));
		// Perfect Works Build's, up to 0.11.4 and from 0.12 on (its arrow alone changed).
		if (Hash == "1b50f6e31037aef08dea344fee7807d8653dad9e" || Hash == "99d49416f6a32075b2feb6e24076864abbe7f323")
		{
			return EBattleMessageLayout::PerfectWorks;
		}
		if (Hash == "4965dd0b4a2e8af202cd764f09c97afadec886c3")
		{
			return EBattleMessageLayout::French;
		}
		return EBattleMessageLayout::Original;
	}
}
