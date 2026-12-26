#include "Battle/BattleIdsForm.h"

#include "Battle/BattleContext.h"
#include "Battle/BattleGameState.h"
#include "Battle/BattlePartySteps.h"
#include "Game/CharacterLooks.h"
#include "Game/GameStateLayout.h"

#include <algorithm>
#include <cstddef>

namespace Weltall::BattleIdsForm
{
	namespace
	{
		constexpr int32 FirstAbility = 22;
		constexpr int32 AbilityEntries = 16;
		constexpr uint8 BigBang = ModsCommand - FirstAbility;
		constexpr uint8 AddedEntry = 8;
		constexpr uint16 TargetsItself = 0x4000;
		/** The animation the System ID mod gives its change, which no command of Fei's own has. */
		constexpr uint16 ModAnimation = 0x5E;
		constexpr uint8 EpCost = 20;
		constexpr int32 InfinityTurns = 6;

		std::array<uint8 FBattleCombatant::*, 7> constexpr Figures{
			&FBattleCombatant::Attack,
			&FBattleCombatant::Defense,
			&FBattleCombatant::Agility,
			&FBattleCombatant::Ether,
			&FBattleCombatant::EtherDefense,
			&FBattleCombatant::Hit,
			&FBattleCombatant::Evade,
		};

		bool IsFei(const FBattleContext& Context, int32 Slot)
		{
			return Slot >= 0 && FBattleContext::IsParty(Slot) && Context.PartyCharacters[static_cast<std::size_t>(Slot)] == FCharacterLooks::Fei;
		}

		FBattleCombatant& Combatant(FBattleContext& Context, int32 Slot)
		{
			return Context.Combatants[static_cast<std::size_t>(Slot)];
		}

		bool IsInGear(const FBattleContext& Context, int32 Slot)
		{
			return Context.ApRecords[static_cast<std::size_t>(Slot)].InGear != 0;
		}

		std::span<FBattleCommand, FIdsFighter::AttackCount> AttacksOf(FBattleContext& Context, int32 Slot)
		{
			return std::span(Context.Commands).subspan(static_cast<std::size_t>(FBattleContext::PartyCommandIndex(Slot, 0))).first<FIdsFighter::AttackCount>();
		}

		void LeaveFootForm(FBattleContext& Context, int32 Slot)
		{
			FBattleIdsForm& Form = Context.IdsForm;
			if (Context.IsIdsFighter(Slot))
			{
				std::copy(Form.OwnAttacks.begin(), Form.OwnAttacks.end(), AttacksOf(Context, Slot).begin());
			}
			FBattleCombatant& Fei = Combatant(Context, Slot);
			for (std::size_t Figure = 0; Figure < Figures.size(); ++Figure)
			{
				Fei.*Figures[Figure] = Form.Own[Figure];
			}
			Form.bOnFoot = false;
			Form.TurnsLeft = 0;
		}
	}

	bool IsModsChange(const FBattleCommand& Command)
	{
		return Command.Targeting == TargetsItself && Command.Animation == ModAnimation;
	}

	FBattleIdsStats StatsOf(const FBattleCombatant& Id)
	{
		FBattleIdsStats Stats{};
		for (std::size_t Figure = 0; Figure < Figures.size(); ++Figure)
		{
			Stats[Figure] = Id.*Figures[Figure];
		}
		return Stats;
	}

	void Prepare(FBattleContext& Context, int32 Slot, std::span<const FBattleCommand> Own)
	{
		if (!IsFei(Context, Slot) || Context.bSpecialParty || Own.size() < static_cast<std::size_t>(FirstAbility + AbilityEntries))
		{
			return;
		}
		if (IsModsChange(Own[ModsCommand]))
		{
			Context.IdsForm.Entry = BigBang;
			return;
		}
		if (!Context.Balance.bIdsForm)
		{
			return;
		}
		Context.IdsForm.Entry = AddedEntry;
		FBattleCommand& Command = Context.Commands[FBattleContext::PartyCommandIndex(Slot, FirstAbility + AddedEntry)];
		Command = {};
		Command.Targeting = TargetsItself;
		Command.EpCost = EpCost;
	}

	bool IsEntry(const FBattleContext& Context, int32 Slot, int32 Entry)
	{
		return Context.IdsForm.Entry != FBattleIdsForm::NoEntry && Entry == Context.IdsForm.Entry && IsFei(Context, Slot) && !IsInGear(Context, Slot);
	}

	bool IsAddedEntry(const FBattleContext& Context, int32 Slot, int32 Entry)
	{
		return Entry == AddedEntry && IsEntry(Context, Slot, Entry);
	}

	bool CanChange(const FBattleContext& Context, int32 Slot)
	{
		if (!IsFei(Context, Slot) || Context.IdsForm.bOnFoot || Context.GameState == nullptr)
		{
			return false;
		}
		const std::size_t Learned = GameStateLayout::LearnedSkillsOffsetOf(FCharacterLooks::Fei) + GameStateLayout::Skills::Abilities;
		return (BattleGameState::Word(*Context.GameState, Learned) & (0x8000u >> BigBang)) != 0;
	}

	void TakeForm(FBattleContext& Context, int32 Slot)
	{
		if (!IsFei(Context, Slot))
		{
			return;
		}
		FBattleIdsForm& Form = Context.IdsForm;
		Form.TurnsLeft = FBattleIdsForm::Turns;
		if (Form.bOnFoot)
		{
			return;
		}
		Form.bOnFoot = true;
		FBattleCombatant& Fei = Combatant(Context, Slot);
		Form.Own = StatsOf(Fei);
		for (std::size_t Figure = 0; Figure < Figures.size(); ++Figure)
		{
			Fei.*Figures[Figure] = std::max(Form.Own[Figure], Context.IdsStats[Figure]);
		}
		if (Context.IsIdsFighter(Slot))
		{
			const std::span<FBattleCommand, FIdsFighter::AttackCount> Attacks = AttacksOf(Context, Slot);
			std::copy(Attacks.begin(), Attacks.end(), Form.OwnAttacks.begin());
			std::copy(Context.IdsFighter->Attacks.begin(), Context.IdsFighter->Attacks.end(), Attacks.begin());
		}
	}

	bool BeginTurn(FBattleContext& Context, int32 Slot)
	{
		FBattleIdsForm& Form = Context.IdsForm;
		if (!IsFei(Context, Slot))
		{
			return false;
		}
		if (Form.bOnFoot)
		{
			if (Form.TurnsLeft > 0)
			{
				--Form.TurnsLeft;
				return false;
			}
			LeaveFootForm(Context, Slot);
			return true;
		}
		if (Form.bInGear)
		{
			const FBattleCombatant& Fei = Combatant(Context, Slot);
			// The turn's start counts Infinity's turns down and ends it at none.
			const bool bInfinityEnds = Fei.AttackLevel != BattleParty::InfinityLevel || Fei.Durations[InfinityTurns] <= 1;
			Form.bInGear = !bInfinityEnds;
			return bInfinityEnds;
		}
		return false;
	}

	void Board(FBattleContext& Context, int32 Slot)
	{
		if (!IsFei(Context, Slot) || !Context.IdsForm.bOnFoot)
		{
			return;
		}
		LeaveFootForm(Context, Slot);
		Context.IdsForm.bInGear = true;
	}

	void FinishBoarding(FBattleContext& Context, int32 Slot)
	{
		if (!IsFei(Context, Slot) || !Context.IdsForm.bInGear)
		{
			return;
		}
		FBattleCombatant& Fei = Combatant(Context, Slot);
		Fei.AttackLevel = BattleParty::InfinityLevel;
		Fei.Durations[InfinityTurns] = FBattleIdsForm::Turns;
	}

	void StartInfinity(FBattleContext& Context, int32 Slot)
	{
		if (Context.IdsForm.Entry != FBattleIdsForm::NoEntry && IsFei(Context, Slot))
		{
			Context.IdsForm.bGearChanges = true;
		}
	}

	bool TakeGearForm(FBattleContext& Context, int32 Slot)
	{
		FBattleIdsForm& Form = Context.IdsForm;
		if (!IsFei(Context, Slot) || !Form.bGearChanges)
		{
			return false;
		}
		Form.bGearChanges = false;
		const bool bChanges = !Form.bInGear;
		Form.bInGear = true;
		return bChanges;
	}
}
