#include "Battle/BattleDeathblowList.h"

#include "Battle/BattleContext.h"
#include "Battle/BattleGameState.h"
#include "Battle/BattleProgram.h"
#include "Battle/IdsFighter.h"
#include "Game/CharacterLooks.h"
#include "Text/MessageTable.h"

#include <algorithm>

namespace Weltall
{
	namespace
	{
		/** Chu-Chu and Maria have no Deathblows. */
		constexpr uint8 ChuChu = 7;
		constexpr uint8 Maria = 8;
		/** A character's Deathblows among their commands. */
		constexpr int32 FirstDeathblowCommand = 7;
		constexpr uint32 ShownPercent = 50;
		constexpr uint8 Fierce = 0;
		constexpr uint8 NoPress = 0xFF;

		/** The buttons that perform a Deathblow: the first pattern that completes it, then Fierce. */
		std::vector<uint8> PressesOf(const FBattleProgramTables& Program, uint8 Character, int32 Deathblow)
		{
			const auto& Completed = Program.Deathblows[Character];
			for (std::size_t Pattern = 0; Pattern < Program.Patterns.size(); ++Pattern)
			{
				if (Completed[Pattern] == Deathblow)
				{
					const auto& Buttons = Program.Patterns[Pattern];
					std::vector<uint8> Presses(Buttons.begin(), std::find(Buttons.begin(), Buttons.end(), NoPress));
					Presses.push_back(Fierce);
					return Presses;
				}
			}
			return {};
		}

		FMemberDeathblows ListMember(const FBattleContext& Battle, const FMesNameTables& Names, uint8 Slot)
		{
			const uint8 Character = Battle.PartyCharacters[Slot];
			const FBattleCombatant& Combatant = Battle.Combatants[Slot];
			FMemberDeathblows Member{Slot, Character, {}};
			if (Battle.GameState == nullptr || Battle.Program == nullptr || !BattleGameState::HasCharacter(Character)
				|| Combatant.Character >= FBattleProgramTables::DeathblowListCount)
			{
				return Member;
			}
			const uint16 Learned = Battle.UsableDeathblows(Character,
				BattleGameState::Word(*Battle.GameState, BattleGameState::SkillsOffset(Character, GameStateLayout::Skills::Deathblows)));
			const bool bFighter = Battle.IsIdsFighter(Slot);
			for (int32 Number = 0; Number < CharacterSkills::DeathblowCount; ++Number)
			{
				FListedDeathblow& Row = Member.Deathblows[static_cast<std::size_t>(Number)];
				if ((Learned & (0x8000u >> Number)) != 0)
				{
					Row.State = FListedDeathblow::EState::Learned;
					Row.Presses = PressesOf(*Battle.Program, Combatant.Character, Number);
					Row.ApCost = Number < CharacterSkills::FirstUpperTier
						? Battle.Commands[static_cast<std::size_t>(FBattleContext::PartyCommandIndex(Slot, FirstDeathblowCommand + Number))].ApCost : 0;
				}
				else if (!bFighter && !Battle.Growth.empty())
				{
					Row.Percent = DeathblowPercent(Combatant.DeathblowCounters, IsUpperDeathblowTierOpen(*Battle.GameState), Character, Number, Battle.Growth);
					Row.State = Row.Percent >= ShownPercent ? FListedDeathblow::EState::Learning : FListedDeathblow::EState::Hidden;
				}
				if (Row.State != FListedDeathblow::EState::Hidden)
				{
					const std::span<const uint8> Name = DeathblowName(Battle, Names, Slot, static_cast<uint8>(Number));
					Row.Name.assign(Name.begin(), Name.end());
				}
			}
			return Member;
		}
	}

	std::span<const uint8> DeathblowName(const FBattleContext& Battle, const FMesNameTables& Names, uint8 Slot, uint8 Deathblow)
	{
		if (Battle.IsIdsFighter(Slot))
		{
			if (Deathblow < FIdsFighter::DeathblowCount && !Battle.IdsFighter->Names[Deathblow].empty())
			{
				return Battle.IdsFighter->Names[Deathblow];
			}
			return Names.String(FCharacterLooks::GrownEmeralda, Deathblow);
		}
		return Names.String(Battle.PartyLooks().Drawn(Battle.PartyCharacters[Slot]), Deathblow);
	}

	std::vector<FMemberDeathblows> ListDeathblows(const FBattleContext& Battle, const FMesNameTables& Names)
	{
		std::vector<FMemberDeathblows> Members;
		for (uint8 Slot = 0; Slot < FBattleContext::PartySlotCount; ++Slot)
		{
			if (Battle.PartyCharacters[Slot] != FBattleContext::NoCharacter)
			{
				Members.push_back(ListMember(Battle, Names, Slot));
			}
		}
		const auto HasNone = [](const FMemberDeathblows& Member) { return Member.Character == ChuChu || Member.Character == Maria; };
		if (!std::all_of(Members.begin(), Members.end(), HasNone))
		{
			std::erase_if(Members, HasNone);
		}
		return Members;
	}
}
