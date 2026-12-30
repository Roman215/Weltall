#include "Battle/BattleDeathblowList.h"

#include "Battle/BattleContext.h"
#include "Battle/BattleProgram.h"
#include "Battle/BattleResult.h"
#include "Battle/IdsFighter.h"
#include "Foundation/LittleEndian.h"
#include "Game/CharacterLooks.h"
#include "Game/GameState.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Menu/MenuResources.h"
#include "Menu/MenuSpriteSheet.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"

#include <catch_amalgamated.hpp>

#include <memory>
#include <optional>
#include <vector>

using namespace Weltall;

namespace
{
	constexpr std::size_t LearnedSkills = 0x16C0;
	constexpr std::size_t LearnedSize = 0x20;
	constexpr uint8 Fei = 0;
	constexpr uint8 ChuChu = 7;
	constexpr uint8 Maria = 8;
	constexpr uint8 Characters = 9;
	using EState = FListedDeathblow::EState;

	/** The disc's tables and a battle of three members, which the tests fill in. */
	struct FListed
	{
		explicit FListed(const FIso9660& Disc) : Text(Testing::LoadMesResident(Disc))
		{
			const auto Executable = ReadBootExecutable(Disc);
			REQUIRE(Executable);
			const auto Index = FGameFileIndex::Read(*Executable);
			REQUIRE(Index);
			auto Tables = FBattleProgramTables::Load(Disc.Image(), *Index);
			REQUIRE(Tables);
			Program.emplace(std::move(*Tables));
			auto Records = FBattleGrowthTable::Load(Disc.Image(), *Index);
			REQUIRE(Records);
			Growth.emplace(std::move(*Records));
			auto Read = FMenuResources::Load(Disc.Image(), *Index, *Executable);
			REQUIRE(Read);
			Menu.emplace(std::move(*Read));
			Battle->GameState = &State;
			Battle->Program = &*Program;
			Battle->Growth = Growth->Bytes();
		}

		void SetMember(std::size_t Slot, uint8 Character)
		{
			Battle->PartyCharacters[Slot] = Character;
			Battle->Combatants[Slot].Character = Character;
		}

		void Learn(uint8 Character, uint16 Deathblows) { LittleEndian::WriteU16(State.Block(), LearnedSkills + Character * LearnedSize, Deathblows); }

		std::vector<FMemberDeathblows> Lists() const { return ListDeathblows(*Battle, Text.NameTables); }

		FMesResident Text;
		std::optional<FBattleProgramTables> Program;
		std::optional<FBattleGrowthTable> Growth;
		std::optional<FMenuResources> Menu;
		FGameState State;
		std::unique_ptr<FBattleContext> Battle = std::make_unique<FBattleContext>();
	};
}

TEST_CASE("A battle's list names each learned Deathblow and shows the buttons the Skills screen shows", "[Battle][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FListed Listed(*Disc);
	const auto& Combos = Listed.Menu->Main().DeathblowCombos;
	constexpr std::size_t ComboLength = 5;
	constexpr uint8 NoIcon = 0xFF;
	for (uint8 Character = 0; Character < Characters; ++Character)
	{
		if (Character == ChuChu || Character == Maria)
		{
			continue;
		}
		INFO("character " << static_cast<int32>(Character));
		Listed.SetMember(0, Character);
		Listed.Learn(Character, 0xFFFF);
		const std::vector<FMemberDeathblows> Members = Listed.Lists();
		REQUIRE(Members.size() == 1);
		const uint16 Learnable = LearnableDeathblowMask(Character, Listed.Growth->Bytes());
		for (std::size_t Number = 0; Number < Members[0].Deathblows.size(); ++Number)
		{
			INFO("Deathblow " << Number);
			const FListedDeathblow& Deathblow = Members[0].Deathblows[Number];
			if ((Learnable & (0x8000u >> Number)) == 0)
			{
				CHECK(Deathblow.State != EState::Learned);
				continue;
			}
			REQUIRE(Deathblow.State == EState::Learned);
			CHECK(Deathblow.Name.size() > 1);
			std::vector<uint16> Shown;
			for (std::size_t Icon = 0; Icon < ComboLength && Combos[Number * ComboLength + Icon] != NoIcon; ++Icon)
			{
				Shown.push_back(MenuButtonRole(Combos[Number * ComboLength + Icon]));
			}
			std::vector<uint16> Performed;
			for (const uint8 Press : Deathblow.Presses)
			{
				Performed.push_back(Press == 0 ? 0x20 : Press == 2 ? 0x80 : 0x10);
			}
			CHECK(Performed == Shown);
		}
	}
}

TEST_CASE("A Deathblow being learned counts the practice of the battle, and shows from half way", "[Battle][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FListed Listed(*Disc);
	Listed.SetMember(0, Fei);
	CHECK(Listed.Lists()[0].Deathblows[1].State == EState::Hidden);

	FBattleCombatant& Member = Listed.Battle->Combatants[0];
	const auto ThresholdOf = [&](std::size_t Number, std::size_t Counter) {
		return LittleEndian::ReadU16(Listed.Growth->Bytes(), Number * CharacterSkills::AttackCounters * 2 + Counter * 2);
	};
	for (std::size_t Counter = 0; Counter < Member.DeathblowCounters.size(); ++Counter)
	{
		const uint16 Threshold = ThresholdOf(1, Counter);
		Member.DeathblowCounters[Counter] = Threshold == 0xFFFF ? uint16{0} : static_cast<uint16>(Threshold * 3 / 4);
	}
	const FListedDeathblow Half = Listed.Lists()[0].Deathblows[1];
	CHECK(Half.State == EState::Learning);
	CHECK(Half.Percent >= 50);
	CHECK(Half.Percent <= 75);
	CHECK(Half.Name.size() > 1);
	CHECK(Half.Presses.empty());
	// The state's own counters are the last battle's until this one ends.
	CHECK(DeathblowPercent(Listed.State, Fei, 1, Listed.Growth->Bytes()) == 0);

	Listed.Learn(Fei, 0x4000);
	CHECK(Listed.Lists()[0].Deathblows[1].State == EState::Learned);
}

TEST_CASE("The list has the members with Deathblows, in the party's order, and names Id's as he fights as himself", "[Battle][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FListed Listed(*Disc);
	Listed.SetMember(0, ChuChu);
	const std::vector<FMemberDeathblows> Nobody = Listed.Lists();
	REQUIRE(Nobody.size() == 1);
	CHECK(Nobody[0].Character == ChuChu);
	Listed.SetMember(1, Fei);
	Listed.SetMember(2, FCharacterLooks::Elly);
	const std::vector<FMemberDeathblows> Members = Listed.Lists();
	REQUIRE(Members.size() == 2);
	CHECK(Members[0].Slot == 1);
	CHECK(Members[1].Slot == 2);

	FIdsFighter Id;
	Id.Names[0] = {0x28, 0x40, 0x00};
	Listed.Battle->IdsFighter = &Id;
	Listed.Battle->IdsForm.bOnFoot = true;
	const FMemberDeathblows AsId = Listed.Lists()[0];
	CHECK(AsId.Deathblows[0].Name == Id.Names[0]);
	for (std::size_t Number = 0; Number < AsId.Deathblows.size(); ++Number)
	{
		CHECK((AsId.Deathblows[Number].State == EState::Learned) == (Number < FIdsFighter::DeathblowCount));
	}
}
