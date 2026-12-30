#include "Battle/BattleIdsForm.h"

#include "Battle/BattleContext.h"
#include "Battle/BattleTurn.h"
#include "Battle/IdsFighter.h"
#include "Foundation/LittleEndian.h"
#include "Game/GameState.h"

#include <catch_amalgamated.hpp>

#include <memory>

using namespace Weltall;

// Fei's change into Id by the rules alone: who may change and by which entry, his figures, his three turns, his gear.
namespace
{
	constexpr int32 FirstAbility = 22;
	constexpr uint8 AddedEntry = 8;
	constexpr uint8 ModEntry = 7;
	constexpr uint16 Itself = 0x4000;
	constexpr uint16 BigBang = 0x0100;
	constexpr std::size_t FeisAbilities = 0x16C0 + 2;
	constexpr std::size_t InfinityTurns = 6;
	constexpr uint8 Infinity = 4;

	/** Elly in slot 0, Fei in slot 1 knowing Big Bang, and Id's figures. */
	struct FParty
	{
		static constexpr int32 Slot = 1;

		FGameState State;
		std::unique_ptr<FBattleContext> Context = std::make_unique<FBattleContext>();
		std::array<FBattleCommand, FBattleTables::CharacterCommandCount> Own{};

		FParty()
		{
			Context->GameState = &State;
			Context->PartyCharacters = {FCharacterLooks::Elly, FCharacterLooks::Fei, FBattleContext::NoCharacter};
			Context->IdsStats = {105, 40, 11, 40, 30, 100, 35};
			Context->Balance.bIdsForm = true;
			LittleEndian::WriteU16(State.Block(), FeisAbilities, BigBang);
			FBattleCombatant& Member = Fei();
			Member.Attack = 60;
			Member.Defense = 50;
			Member.Agility = 9;
			Member.Ether = 20;
			Member.EtherDefense = 31;
			Member.Hit = 90;
			Member.Evade = 10;
		}

		FBattleCombatant& Fei() { return Context->Combatants[Slot]; }
		void Prepare() { BattleIdsForm::Prepare(*Context, Slot, Own); }
	};
}

TEST_CASE("Fei's change is the first empty entry of his Ether list, on where the player has it on", "[Battle]")
{
	FParty Party;
	FBattleContext& Context = *Party.Context;
	SECTION("off, there is none")
	{
		Context.Balance.bIdsForm = false;
		Party.Prepare();
		CHECK(Context.IdsForm.Entry == FBattleIdsForm::NoEntry);
		CHECK_FALSE(BattleIdsForm::IsEntry(Context, FParty::Slot, AddedEntry));
		CHECK(Context.Commands[FBattleContext::PartyCommandIndex(FParty::Slot, FirstAbility + AddedEntry)].EpCost == 0);
	}
	SECTION("on, it is a command on himself for 20 EP")
	{
		Party.Prepare();
		CHECK(BattleIdsForm::IsEntry(Context, FParty::Slot, AddedEntry));
		CHECK(BattleIdsForm::IsAddedEntry(Context, FParty::Slot, AddedEntry));
		CHECK_FALSE(BattleIdsForm::IsEntry(Context, FParty::Slot, ModEntry));
		CHECK_FALSE(BattleIdsForm::IsEntry(Context, 0, AddedEntry));
		const FBattleCommand& Command = Context.Commands[FBattleContext::PartyCommandIndex(FParty::Slot, FirstAbility + AddedEntry)];
		CHECK(Command.Targeting == Itself);
		CHECK(Command.EpCost == 20);
		// In a gear the list is the gear's own.
		Context.ApRecords[FParty::Slot].InGear = 1;
		CHECK_FALSE(BattleIdsForm::IsEntry(Context, FParty::Slot, AddedEntry));
	}
	SECTION("a disc patched with the mod has its own entry, whatever the player's choice")
	{
		Context.Balance.bIdsForm = false;
		Party.Own[FirstAbility + ModEntry].Targeting = Itself;
		Party.Own[FirstAbility + ModEntry].Animation = 0x5E;
		Party.Prepare();
		CHECK(BattleIdsForm::IsEntry(Context, FParty::Slot, ModEntry));
		CHECK_FALSE(BattleIdsForm::IsAddedEntry(Context, FParty::Slot, ModEntry));
		CHECK_FALSE(BattleIdsForm::IsEntry(Context, FParty::Slot, AddedEntry));
	}
	SECTION("a disc with a fighter of Id's own, its entry taken by a rebalance, has the added one whatever the player's choice")
	{
		const FIdsFighter Id;
		Context.IdsFighter = &Id;
		Context.Balance.bIdsForm = false;
		Party.Prepare();
		CHECK(BattleIdsForm::IsAddedEntry(Context, FParty::Slot, AddedEntry));
	}
	SECTION("a special party's Fei has none, nor has anyone else")
	{
		BattleIdsForm::Prepare(Context, 0, Party.Own);
		CHECK(Context.IdsForm.Entry == FBattleIdsForm::NoEntry);
		Context.bSpecialParty = true;
		Party.Prepare();
		CHECK(Context.IdsForm.Entry == FBattleIdsForm::NoEntry);
	}
}

TEST_CASE("Fei may change once he knows Big Bang, and not while he is Id", "[Battle]")
{
	FParty Party;
	FBattleContext& Context = *Party.Context;
	Party.Prepare();
	CHECK(BattleIdsForm::CanChange(Context, FParty::Slot));
	CHECK_FALSE(BattleIdsForm::CanChange(Context, 0));
	BattleIdsForm::TakeForm(Context, FParty::Slot);
	CHECK_FALSE(BattleIdsForm::CanChange(Context, FParty::Slot));
	Context.IdsForm.bOnFoot = false;
	LittleEndian::WriteU16(Party.State.Block(), FeisAbilities, static_cast<uint16>(0xFFFF & ~BigBang));
	CHECK_FALSE(BattleIdsForm::CanChange(Context, FParty::Slot));
}

TEST_CASE("Fei is Id for three of his turns, with Id's figures where they are higher, then himself again", "[Battle]")
{
	FParty Party;
	FBattleContext& Context = *Party.Context;
	Party.Prepare();
	CHECK_FALSE(BattleIdsForm::BeginTurn(Context, FParty::Slot));
	CHECK_FALSE(Context.PartyLooks().IsId(FCharacterLooks::Fei));
	BattleIdsForm::TakeForm(Context, FParty::Slot);
	const auto Figures = [&Party]() { return BattleIdsForm::StatsOf(Party.Fei()); };
	const FBattleIdsStats Own{60, 50, 9, 20, 31, 90, 10};
	const FBattleIdsStats Id{105, 50, 11, 40, 31, 100, 35};
	CHECK(Figures() == Id);
	CHECK(Context.PartyLooks().IsId(FCharacterLooks::Fei));
	CHECK_FALSE(Context.ChosenLooks().IsId(FCharacterLooks::Fei));
	for (int32 Turn = 0; Turn < 3; ++Turn)
	{
		INFO("turn " << Turn);
		// Another member's turn counts nothing.
		CHECK_FALSE(BattleIdsForm::BeginTurn(Context, 0));
		CHECK_FALSE(BattleIdsForm::BeginTurn(Context, FParty::Slot));
		CHECK(Context.IdsForm.bOnFoot);
		CHECK(Figures() == Id);
	}
	CHECK(BattleIdsForm::BeginTurn(Context, FParty::Slot));
	CHECK_FALSE(Context.IdsForm.bOnFoot);
	CHECK(Figures() == Own);
	CHECK_FALSE(Context.PartyLooks().IsId(FCharacterLooks::Fei));
	CHECK(BattleIdsForm::CanChange(Context, FParty::Slot));
	CHECK_FALSE(BattleIdsForm::BeginTurn(Context, FParty::Slot));
}

TEST_CASE("Id who boards rides Id's gear in Infinity until it ends, his figures Fei's own", "[Battle]")
{
	FParty Party;
	FBattleContext& Context = *Party.Context;
	Party.Prepare();
	BattleIdsForm::Board(Context, FParty::Slot);
	CHECK_FALSE(Context.IdsForm.bInGear);
	BattleIdsForm::TakeForm(Context, FParty::Slot);
	BattleIdsForm::Board(Context, FParty::Slot);
	CHECK(Party.Fei().Attack == 60);
	CHECK(Context.PartyLooks().WearsIdsGear(FCharacterLooks::Weltall));
	Context.ApRecords[FParty::Slot].InGear = 1;
	BattleIdsForm::FinishBoarding(Context, FParty::Slot);
	CHECK(Party.Fei().AttackLevel == Infinity);
	CHECK(Party.Fei().Durations[InfinityTurns] == 3);
	for (int32 Turn = 0; Turn < 3; ++Turn)
	{
		INFO("turn " << Turn);
		CHECK_FALSE(BattleIdsForm::BeginTurn(Context, FParty::Slot));
		PrepareGearTurn(Context, FParty::Slot);
		CHECK(Context.GearTurn.Level == Infinity);
		CHECK(Context.PartyLooks().WearsIdsGear(FCharacterLooks::Weltall));
	}
	CHECK(BattleIdsForm::BeginTurn(Context, FParty::Slot));
	CHECK_FALSE(Context.PartyLooks().WearsIdsGear(FCharacterLooks::Weltall));
	CHECK_FALSE(BattleIdsForm::BeginTurn(Context, FParty::Slot));
}

TEST_CASE("Fei uses every Infinity attack while his gear is Id's, whatever his level has taught him", "[Battle]")
{
	FParty Party;
	FBattleContext& Context = *Party.Context;
	constexpr uint16 Learned = 0x1C00;
	CHECK(Context.UsableGearAttacks(FCharacterLooks::Fei, Learned) == Learned);
	Context.IdsForm.bInGear = true;
	CHECK(Context.UsableGearAttacks(FCharacterLooks::Fei, Learned) == (Learned | 0x000E));
	CHECK(Context.UsableGearAttacks(FCharacterLooks::Elly, Learned) == Learned);
}

TEST_CASE("System Id makes any gear of Fei's Id's, once its turn has played", "[Battle]")
{
	const uint8 Gear = GENERATE(FCharacterLooks::Weltall, FCharacterLooks::Weltall2, FCharacterLooks::Xenogears);
	FParty Party;
	FBattleContext& Context = *Party.Context;
	Context.ApRecords[FParty::Slot].InGear = 1;
	Party.Fei().Gear = Gear;
	BattleIdsForm::StartInfinity(Context, FParty::Slot);
	CHECK_FALSE(BattleIdsForm::TakeGearForm(Context, FParty::Slot));
	Party.Prepare();
	BattleIdsForm::StartInfinity(Context, FParty::Slot);
	CHECK_FALSE(Context.IdsForm.bInGear);
	CHECK(BattleIdsForm::TakeGearForm(Context, FParty::Slot));
	CHECK(Context.PartyLooks().WearsIdsGear(Gear));
	CHECK_FALSE(BattleIdsForm::TakeGearForm(Context, FParty::Slot));
	// Used again while it lasts, there is nothing to change.
	BattleIdsForm::StartInfinity(Context, FParty::Slot);
	CHECK_FALSE(BattleIdsForm::TakeGearForm(Context, FParty::Slot));
	CHECK(Context.IdsForm.bInGear);
	// Another's Infinity is no change of Fei's.
	Context.IdsForm.bInGear = false;
	BattleIdsForm::StartInfinity(Context, 0);
	CHECK_FALSE(BattleIdsForm::TakeGearForm(Context, FParty::Slot));
}

TEST_CASE("Where the disc has a fighter of Id's own, Fei fights with his attacks while he is Id", "[Battle]")
{
	FParty Party;
	FBattleContext& Context = *Party.Context;
	const auto Attack = [&Context](std::size_t Number) -> FBattleCommand&
	{
		return Context.Commands[static_cast<std::size_t>(FBattleContext::PartyCommandIndex(FParty::Slot, static_cast<int32>(Number)))];
	};
	constexpr std::size_t Deathblow = 13;
	constexpr uint8 HisEffect = 0x13;
	FIdsFighter Id;
	for (std::size_t Number = 0; Number < FIdsFighter::AttackCount; ++Number)
	{
		Id.Attacks[Number].Power = 90;
		Attack(Number).Power = 10;
	}
	Id.Attacks[Deathblow].Flags = BattleCommandFlags::OwnAnimation;
	Id.Attacks[Deathblow].Animation = HisEffect;
	Attack(FirstAbility).Power = 10;
	Context.IdsFighter = &Id;
	Context.Slots[FParty::Slot].Occupant = FCharacterLooks::Fei;
	Party.Prepare();
	CHECK_FALSE(Context.IsIdsFighter(FParty::Slot));
	CHECK(Context.UsableDeathblows(FCharacterLooks::Fei, 0x8000) == 0x8000);
	CHECK(Context.DrawnOccupant(FParty::Slot) == FCharacterLooks::Fei);

	BattleIdsForm::TakeForm(Context, FParty::Slot);
	CHECK(Context.IsIdsFighter(FParty::Slot));
	CHECK_FALSE(Context.IsIdsFighter(0));
	CHECK_FALSE(Context.IsStoryId(FParty::Slot));
	CHECK(Context.PartyLooks().IsId(FCharacterLooks::Fei));
	CHECK(Attack(0).Power == 90);
	CHECK(Attack(FIdsFighter::AttackCount - 1).Power == 90);
	// His magic stays Fei's, and so do its effects.
	CHECK(Attack(FirstAbility).Power == 10);
	CHECK(Context.EffectOwner(FParty::Slot, HisEffect) == FCharacterLooks::GrownEmeralda);
	CHECK(Context.EffectOwner(FParty::Slot, 0x1E) == FCharacterLooks::Fei);
	CHECK(Context.UsableDeathblows(FCharacterLooks::Fei, 0x8000) == FIdsFighter::Learned);
	CHECK(Context.UsableDeathblows(FCharacterLooks::Elly, 0x8000) == 0x8000);
	CHECK(Context.DrawnOccupant(FParty::Slot) != FCharacterLooks::Fei);

	SECTION("until his turns are over")
	{
		for (int32 Turn = 0; Turn < 3; ++Turn)
		{
			CHECK_FALSE(BattleIdsForm::BeginTurn(Context, FParty::Slot));
		}
		CHECK(Attack(0).Power == 90);
		CHECK(BattleIdsForm::BeginTurn(Context, FParty::Slot));
	}
	SECTION("until he boards")
	{
		BattleIdsForm::Board(Context, FParty::Slot);
	}
	CHECK(Attack(0).Power == 10);
	CHECK(Attack(FIdsFighter::AttackCount - 1).Power == 10);
	CHECK_FALSE(Context.IsIdsFighter(FParty::Slot));
	CHECK(Context.UsableDeathblows(FCharacterLooks::Fei, 0x8000) == 0x8000);
}

TEST_CASE("Without a fighter of Id's own, the story's Id stands in for him", "[Battle]")
{
	FParty Party;
	FBattleContext& Context = *Party.Context;
	Party.Prepare();
	CHECK_FALSE(Context.IsStoryId(FParty::Slot));
	BattleIdsForm::TakeForm(Context, FParty::Slot);
	CHECK(Context.IsStoryId(FParty::Slot));
	CHECK_FALSE(Context.IsStoryId(0));
	CHECK_FALSE(Context.IsIdsFighter(FParty::Slot));
}

TEST_CASE("True Id stays the looks' own: the change alone does not give it", "[Battle]")
{
	FParty Party;
	FBattleContext& Context = *Party.Context;
	Party.Fei().Gear = FCharacterLooks::Xenogears;
	Context.IdsForm.bInGear = true;
	CHECK_FALSE(Context.IsTrueId(FParty::Slot, 1));
	FCharacterLooks Looks;
	REQUIRE(Looks.Switch(FCharacterLooks::Fei));
	Party.State.SetCharacterLooks(Looks);
	CHECK(Context.IsTrueId(FParty::Slot, 1));
}
