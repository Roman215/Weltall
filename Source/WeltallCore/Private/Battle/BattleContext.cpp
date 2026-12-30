#include "Battle/BattleContext.h"

#include "Battle/Show/BattleSpriteFiles.h"
#include "Game/CharacterSkills.h"
#include "Game/GameState.h"

namespace Weltall
{
	bool FBattleContext::IsLoadedCommand(int32 Index)
	{
		if (Index < 0 || Index >= CommandRecordCount)
		{
			return false;
		}
		if (Index < FirstGearCommand)
		{
			return true;
		}
		if (Index < FirstEnemyCommand)
		{
			return (Index - FirstGearCommand) % GearTableSize < FBattleTables::GearCommandCount;
		}
		return Index - FirstEnemyCommand < FBattleTables::EnemyCommandCount;
	}

	uint16 FBattleContext::UsableDeathblows(uint8 Character, uint16 Learned) const
	{
		if (Character == FCharacterLooks::Fei && IdsForm.bOnFoot && IdsFighter != nullptr)
		{
			return FIdsFighter::Learned;
		}
		return Growth.empty() ? Learned : Learned & LearnableDeathblowMask(Character, Growth);
	}

	uint16 FBattleContext::UsableGearAttacks(uint8 Character, uint16 Learned) const
	{
		constexpr uint16 InfinityAttacks = 0x000E;
		return Character == FCharacterLooks::Fei && IdsForm.bInGear ? static_cast<uint16>(Learned | InfinityAttacks) : Learned;
	}

	FCharacterLooks FBattleContext::PartyLooks() const
	{
		FCharacterLooks Looks = ChosenLooks();
		if ((IdsForm.bOnFoot || IdsForm.bInGear) && !Looks.IsId(FCharacterLooks::Fei))
		{
			Looks.Switch(FCharacterLooks::Fei);
		}
		return Looks;
	}

	FCharacterLooks FBattleContext::ChosenLooks() const
	{
		if (GameState == nullptr)
		{
			return {};
		}
		const bool bStaged = (Formation.Flags & (FormationFlags::EventBattle | FormationFlags::SpecialParty)) != 0;
		return bStaged ? GameState->CharacterLooks().WithOwnNumbering() : GameState->CharacterLooks();
	}

	bool FBattleContext::IsTrueId(int32 Slot, int32 Special) const
	{
		constexpr int32 Infinity = 1;
		return Slot >= 0 && IsParty(Slot) && Special == Infinity && Combatants[static_cast<std::size_t>(Slot)].Gear == FCharacterLooks::Xenogears
			&& ChosenLooks().WearsIdsGear(FCharacterLooks::Xenogears);
	}

	bool FBattleContext::IsIdsFighter(int32 Slot) const
	{
		const std::size_t Member = static_cast<std::size_t>(Slot);
		return Member < PartySlotCount && IdsForm.bOnFoot && IdsFighter != nullptr && PartyCharacters[Member] == FCharacterLooks::Fei;
	}

	bool FBattleContext::IsStoryId(int32 Slot) const
	{
		const std::size_t Member = static_cast<std::size_t>(Slot);
		return Member < PartySlotCount && PartyLooks().IsId(PartyCharacters[Member]) && !IsIdsFighter(Slot);
	}

	uint8 FBattleContext::DrawnOccupant(int32 Slot) const
	{
		if (IsIdsFighter(Slot))
		{
			return FBattleSpriteFiles::IdsFighter;
		}
		const uint8 Occupant = Slots[static_cast<std::size_t>(Slot)].Occupant;
		return IsParty(Slot) ? PartyLooks().Drawn(Occupant) : Occupant;
	}

	uint8 FBattleContext::EffectOwner(int32 Slot, uint8 Code) const
	{
		if (IsIdsFighter(Slot))
		{
			// The mod puts his effects in the grown Emeralda's places; what else he casts is Fei's.
			return IdsFighter->HasEffect(Code) ? FCharacterLooks::GrownEmeralda : FCharacterLooks::Fei;
		}
		return DrawnOccupant(Slot);
	}
}
