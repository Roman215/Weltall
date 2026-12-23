#include "Field/FieldScriptFixes.h"

#include <algorithm>
#include <array>
#include <vector>

namespace Weltall
{
	namespace
	{
		struct FScriptFix
		{
			int32 Map = 0;
			uint16 Offset = 0;
			std::array<uint8, 4> Was{};
			std::array<uint8, 4> Now{};
			bool FEventOptions::*Option = nullptr;
		};

		constexpr FScriptFix Fixes[] = {
			// The hotel's head count (actor 14's script 4) asks twice whether party slot 1 is empty, so a party
			// of two pays for three; its second If names slot 2's variable instead.
			{104, 0x39F, {0x02, 0x40, 0x00, 0xFF}, {0x02, 0x42, 0x00, 0xFF}, &FEventOptions::bHotelCountsWholeParty},
			// FE 62 (volume, channel) at 0066, 0080, 00BA and 00C6 names volume 0 or 1 on channel 30 for the
			// sounds just started on channels 0 and 1: volume 30 on them, the two operands' low bytes swapped.
			{272, 0x68, {0x00, 0x80, 0x1E, 0x80}, {0x1E, 0x80, 0x00, 0x80}, &FEventOptions::bShipSoundsAtTheirVolume},
			{272, 0x82, {0x00, 0x80, 0x1E, 0x80}, {0x1E, 0x80, 0x00, 0x80}, &FEventOptions::bShipSoundsAtTheirVolume},
			{272, 0xBC, {0x01, 0x80, 0x1E, 0x80}, {0x1E, 0x80, 0x01, 0x80}, &FEventOptions::bShipSoundsAtTheirVolume},
			{272, 0xC8, {0x00, 0x80, 0x1E, 0x80}, {0x1E, 0x80, 0x00, 0x80}, &FEventOptions::bShipSoundsAtTheirVolume},
			// Actor 11's script 7 fades channel 12 (FE 8C at 0944) where the room's sound plays on channel 3.
			{670, 0x946, {0x00, 0x80, 0x0C, 0x80}, {0x00, 0x80, 0x03, 0x80}, &FEventOptions::bMemoryAmbienceFades},
			// Citan leaves the party 20 ticks into a fade of 45: the wait is the fade's.
			{211, 0x2EC, {0x26, 0x14, 0x80, 0xFE}, {0x26, 0x2D, 0x80, 0xFE}, &FEventOptions::bScenesEndInTheDark},
			{211, 0x35D, {0x26, 0x14, 0x80, 0xFE}, {0x26, 0x2D, 0x80, 0xFE}, &FEventOptions::bScenesEndInTheDark},
			// The second of three films in a row runs one picture past its white end, onto a black one; the first stops on white
			// (the Japanese release's film is white there too).
			{618, 0xC78, {0xE1, 0x06, 0x10, 0x07}, {0xE1, 0x06, 0x0F, 0x07}, &FEventOptions::bScenesEndInTheDark},
			// The cathedral's entrances 3 and 4 have each other's facing (their last byte): out of a side room, the leader faced its door.
			{95, 0x19, {0x01, 0x01, 0xFF, 0x02}, {0x01, 0x01, 0xFF, 0x06}, &FEventOptions::bTownSlips},
			{95, 0x20, {0x01, 0x01, 0xFF, 0x06}, {0x01, 0x01, 0xFF, 0x02}, &FEventOptions::bTownSlips},
			// The wife's talk starts itself where it means her husband's (actor 15's), which has the couple's words.
			{124, 0x216, {0x07, 0x10, 0x02, 0x00}, {0x07, 0x0F, 0x02, 0x00}, &FEventOptions::bTownSlips},
			// At the tables of Bledavik's restaurant and cafe each of the party loads its own sitting set (FE 4A: six times the
			// character's number); Emeralda loads the child afloat, and grown up the child hugging her knees. Hers are 36 and 54.
			{118, 0x215, {0xFE, 0x4A, 0x57, 0x80}, {0xFE, 0x4A, 0x24, 0x80}, &FEventOptions::bTownSlips},
			{118, 0x329, {0xFE, 0x4A, 0x58, 0x80}, {0xFE, 0x4A, 0x36, 0x80}, &FEventOptions::bTownSlips},
			{123, 0x309, {0xFE, 0x4A, 0x57, 0x80}, {0xFE, 0x4A, 0x24, 0x80}, &FEventOptions::bTownSlips},
			{123, 0x40D, {0xFE, 0x4A, 0x58, 0x80}, {0xFE, 0x4A, 0x36, 0x80}, &FEventOptions::bTownSlips},
			// Trading Midori's Ring away clears the bit that says it was found, so it lies in Citan's house again: the bit stays.
			{697, 0x180, {0x3B, 0xC4, 0x02, 0x03}, {0x3A, 0xC4, 0x02, 0x03}, &FEventOptions::bTownSlips},
		};

		/** Instructions that come before the ones they should follow, which stand right after them. */
		struct FScriptOrderFix
		{
			int32 Map = 0;
			uint16 Offset = 0;
			std::span<const uint8> Early;
			std::span<const uint8> Late;
			bool FEventOptions::*Option = nullptr;
		};

		// The soldier whose bike Fei takes, and the bike: removed, then the screen fades (FadeOut #15, Wait #15).
		constexpr std::array<uint8, 4> SoldierLeaves{0x29, 0x0A, 0x29, 0x09};
		constexpr std::array<uint8, 6> RideFades{0xB4, 0x0F, 0x80, 0x26, 0x0F, 0x80};
		// Citan, on the deck, halfway through the fade.
		constexpr std::array<uint8, 3> CitanLeaves{0xFE, 0x19, 0x02};
		// Everyone on the bridge but the leader, as the fade starts.
		constexpr std::array<uint8, 38> BridgeLeaves{0xFE, 0x9F, 0x01, 0x03, 0x80, 0xFE, 0x19, 0x02, 0xFE, 0x19, 0x01, 0xFE, 0x19, 0x04, 0xFE, 0x19, 0x05,
			0xFE, 0x19, 0x06, 0xFE, 0x19, 0x07, 0xFE, 0x19, 0x08, 0xFE, 0x19, 0x09, 0xFE, 0x19, 0x0B, 0xFE, 0x19, 0x0A, 0xFE, 0x19, 0x03};
		constexpr std::array<uint8, 3> SixteenTicks{0x26, 0x10, 0x80};

		constexpr FScriptOrderFix OrderFixes[] = {
			{50, 0x9EE, SoldierLeaves, RideFades, &FEventOptions::bScenesEndInTheDark},
			{281, 0xBE, CitanLeaves, SixteenTicks, &FEventOptions::bScenesEndInTheDark},
			{287, 0x560, BridgeLeaves, SixteenTicks, &FEventOptions::bScenesEndInTheDark},
		};

		bool Matches(const FEventScripts& Scripts, std::size_t Offset, std::span<const uint8> Bytes)
		{
			return Offset <= Scripts.CodeSize() && Bytes.size() <= Scripts.CodeSize() - Offset
				&& std::equal(Bytes.begin(), Bytes.end(), Scripts.Code() + Offset);
		}

		void FixPerfectWorksGranny(FEventScripts& Scripts)
		{
			// If Bart is away, end the conversation before the next story branch.
			constexpr std::array<uint8, 4> Branch{0x91, 0x03, 0x99, 0x08};
			constexpr std::array<uint8, 4> FixedBranch{0x91, 0x03, 0x95, 0x08};
			constexpr std::array<uint8, 6> Target{0x00, 0x85, 0x3A, 0x80, 0xA4, 0x08};
			if (Matches(Scripts, 0x895, Target))
			{
				Scripts.Replace(0x872, Branch, FixedBranch);
			}
		}

		void FixPerfectWorksHangar(FEventScripts& Scripts)
		{
			// Perfect Works moved the party's platform scripts to make room for Fei's dialogue.
			// The false branch in the shared init and the jumps from the other party actors still use stale addresses.
			if (Scripts.ActorCount() < 2 || Scripts.EntryPoint(1, 4) != 0x199 || Scripts.EntryPoint(1, 5) != 0x1AC
				|| Scripts.EntryPoint(1, 8) != 0x1D0)
			{
				return;
			}
			constexpr std::array<uint8, 8> Init{0x02, 0x02, 0x00, 0x00, 0x00, 0x40, 0x64, 0x01};
			constexpr std::array<uint8, 8> FixedInit{0x02, 0x02, 0x00, 0x00, 0x00, 0x40, 0x66, 0x01};
			Scripts.Replace(0x152, Init, FixedInit);
			constexpr std::array<uint8, 8> Ride{0x01, 0xA1, 0x01, 0x00, 0x01, 0xB4, 0x01, 0x00};
			constexpr std::array<uint8, 8> FixedRide{0x01, 0x99, 0x01, 0x00, 0x01, 0xAC, 0x01, 0x00};
			constexpr std::array<std::size_t, 10> RideOffsets{0x203, 0x289, 0x2EF, 0x304, 0x319, 0x32E, 0x343, 0x358, 0x36D, 0x382};
			for (const std::size_t Offset : RideOffsets)
			{
				Scripts.Replace(Offset, Ride, FixedRide);
			}
		}

		void FixPerfectWorksNarrationFade(FEventScripts& Scripts)
		{
			// Once the fade reaches zero, hide the actor and return to the narration.
			constexpr std::array<uint8, 8> Branch{0x02, 0x02, 0x04, 0x00, 0x00, 0x42, 0x87, 0x02};
			constexpr std::array<uint8, 8> FixedBranch{0x02, 0x02, 0x04, 0x00, 0x00, 0x42, 0x8E, 0x02};
			constexpr std::array<uint8, 5> Target{0x01, 0x74, 0x02, 0x23, 0x00};
			if (Matches(Scripts, 0x28B, Target))
			{
				Scripts.Replace(0x274, Branch, FixedBranch);
			}
		}
	}

	void ApplyFieldScriptFixes(int32 Map, FEventScripts& Scripts, const FEventOptions& Options)
	{
		switch (Map)
		{
		case 75:
			FixPerfectWorksGranny(Scripts);
			break;
		case 84:
			FixPerfectWorksHangar(Scripts);
			break;
		case 618:
			FixPerfectWorksNarrationFade(Scripts);
			break;
		}
		for (const FScriptFix& Fix : Fixes)
		{
			if (Fix.Map == Map && Options.*Fix.Option)
			{
				Scripts.Replace(Fix.Offset, Fix.Was, Fix.Now);
			}
		}
		for (const FScriptOrderFix& Fix : OrderFixes)
		{
			if (Fix.Map == Map && Options.*Fix.Option)
			{
				std::vector<uint8> Was(Fix.Early.begin(), Fix.Early.end());
				Was.insert(Was.end(), Fix.Late.begin(), Fix.Late.end());
				std::vector<uint8> Now(Fix.Late.begin(), Fix.Late.end());
				Now.insert(Now.end(), Fix.Early.begin(), Fix.Early.end());
				Scripts.Replace(Fix.Offset, Was, Now);
			}
		}
	}
}
