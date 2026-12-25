#include "Game/GameStagedState.h"

#include "Field/EventContext.h"
#include "Foundation/LittleEndian.h"
#include "Game/CharacterLooks.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Game/GameState.h"

#include <initializer_list>
#include <span>

namespace Weltall
{
	namespace
	{
		/** The state block's places the state's accessors do not name. */
		constexpr std::size_t CharacterRecords = 0x26C;
		constexpr std::size_t CharacterRecordSize = 0xA4;
		/** A character's counts toward the Deathblows each basic attack teaches: seven words. */
		constexpr std::size_t DeathblowCounters = 0x90;
		constexpr std::size_t GearRecords = 0x978;
		constexpr std::size_t GearRecordSize = 0xA4;
		constexpr std::size_t GearFuel = 0x38;
		constexpr std::size_t GearMaxFuel = 0x3A;
		constexpr std::size_t GearHp = 0x60;
		constexpr std::size_t GearMaxHp = 0x64;
		/** What each character has learned: its Deathblows' word, then its abilities', the first learned at bit 15. */
		constexpr std::size_t LearnedSkills = 0x16C0;
		constexpr std::size_t LearnedSkillsSize = 0x20;
		constexpr std::size_t LearnedAbilities = 0x02;
		constexpr std::size_t LearnedGearDeathblows = 0x04;
		constexpr std::size_t ApPerTurn = 0x17;
		constexpr std::size_t LearnedSpecials = 0x1A;
		constexpr std::size_t ExpToNextLevel = 0x44;
		constexpr std::size_t EtherExpToNextLevel = 0x48;

		std::size_t CharacterRecord(int32 Character)
		{
			return CharacterRecords + static_cast<std::size_t>(Character) * CharacterRecordSize;
		}

		std::size_t GearRecord(int32 Gear)
		{
			return GearRecords + static_cast<std::size_t>(Gear) * GearRecordSize;
		}

		std::size_t Learned(int32 Character)
		{
			return LearnedSkills + static_cast<std::size_t>(Character) * LearnedSkillsSize;
		}

		/** The inventory's lists, as the scripts' item codes number them. */
		enum EInventoryList : int32
		{
			Items = 0,
			Weapons = 1,
			Accessories = 2,
			GearWeapons = 3,
			GearParts = 4,
		};

		constexpr int32 Fei = 0;
		constexpr int32 Elly = 1;
		constexpr int32 Citan = 2;
		constexpr int32 WeltallGear = 0;

		struct FStocked
		{
			uint8 Item;
			uint8 Count;
		};

		/** Fills a list's first slots. */
		void Stock(FGameState& State, int32 List, std::initializer_list<FStocked> Entries)
		{
			const std::span<uint8> Counts = State.InventoryCounts(List);
			const std::span<uint8> Ids = State.InventoryItems(List);
			std::size_t Slot = 0;
			for (const auto& [Item, Count] : Entries)
			{
				Ids[Slot] = Item;
				Counts[Slot] = Count;
				++Slot;
			}
		}

		void SetWord(FGameState& State, std::size_t At, uint16 Value)
		{
			LittleEndian::WriteU16(State.Block(), At, Value);
		}

		void Hurt(FGameState& State, int32 Character, int32 HpPercent, int32 EpPercent)
		{
			using EPoints = FGameState::ECharacterPoints;
			State.SetCharacterPoints(Character, EPoints::Hp, static_cast<uint16>(State.CharacterPoints(Character, EPoints::MaxHp) * HpPercent / 100));
			State.SetCharacterPoints(Character, EPoints::Ep, static_cast<uint16>(State.CharacterPoints(Character, EPoints::MaxEp) * EpPercent / 100));
		}
	}

	void MakeFullState(FGameState& State)
	{
		State.SetJoinedCharacters(0x01FF);
		State.SetMenuCharacters(0x07FF);
		State.SetParty({Fei, Elly, Citan});
		State.SetGold(123456);
		Stock(State, Items, {{1, 5}, {6, 3}, {10, 2}, {50, 1}, {57, 12}, {51, 1}, {2, 1}, {3, 2}, {4, 1}, {7, 1}, {12, 3}, {13, 1}, {15, 1}, {19, 1},
			{21, 1}, {25, 1}, {35, 1}, {44, 1}, {58, 2}, {5, 1}, {9, 1}, {8, 120}});
		Stock(State, Weapons, {{1, 3}, {32, 1}, {33, 2}, {50, 2}, {51, 1}, {53, 3}, {54, 1}, {56, 1}, {67, 3}, {68, 1}, {57, 1}, {58, 2}});
		Stock(State, Accessories, {{2, 1}, {3, 2}, {17, 3}, {18, 99}, {90, 5}, {91, 1}, {93, 1}, {94, 2}, {98, 1}, {99, 1}, {104, 1}, {116, 1}, {25, 1}});
		Stock(State, GearParts, {{2, 1}, {5, 2}, {43, 1}, {45, 3}, {49, 1}, {10, 1}, {90, 3}});
		Stock(State, GearWeapons, {{32, 1}, {33, 1}, {51, 3}, {54, 2}, {57, 1}, {61, 1}});
		Hurt(State, Fei, 40, 100);
		Hurt(State, Elly, 75, 50);
		Hurt(State, Citan, 90, 20);
		// Fei's first three Deathblows and abilities, Citan's first and fifth Deathblows and first ability.
		SetWord(State, Learned(Fei), 0xE000);
		SetWord(State, Learned(Fei) + LearnedAbilities, 0xE000);
		SetWord(State, Learned(Citan), 0x8800);
		SetWord(State, Learned(Citan) + LearnedAbilities, 0x8000);
		for (std::size_t Attack = 0; Attack < 7; ++Attack)
		{
			SetWord(State, CharacterRecord(Fei) + DeathblowCounters + 2 * Attack, static_cast<uint16>((Attack + 1) * 37 % 400));
			SetWord(State, CharacterRecord(Citan) + DeathblowCounters + 2 * Attack, static_cast<uint16>((Attack + 1) * 91 % 700));
		}
		const std::size_t Gear = GearRecord(WeltallGear);
		const uint32 MaxHp = LittleEndian::ReadU32(State.Block(), Gear + GearMaxHp);
		LittleEndian::WriteU32(State.Block(), Gear + GearHp, MaxHp * 2 / 3);
		SetWord(State, Gear + GearFuel, static_cast<uint16>(LittleEndian::ReadU16(State.Block(), Gear + GearMaxFuel) / 2));
	}

	void SetTurnAp(FGameState& State, uint8 Ap)
	{
		for (int32 Character = 0; Character < FGameState::CharacterCount; ++Character)
		{
			State.Block()[Learned(Character) + ApPerTurn] = Ap;
		}
	}

	void SetNearDeath(FGameState& State)
	{
		for (int32 Character = 0; Character < FGameState::CharacterCount; ++Character)
		{
			State.SetCharacterPoints(Character, FGameState::ECharacterPoints::Hp, 1);
		}
	}

	void SetNearNextLevel(FGameState& State)
	{
		for (int32 Character = 0; Character < FGameState::CharacterCount; ++Character)
		{
			LittleEndian::WriteU32(State.Block(), CharacterRecord(Character) + ExpToNextLevel, 1);
			LittleEndian::WriteU32(State.Block(), CharacterRecord(Character) + EtherExpToNextLevel, 1);
		}
		SetWord(State, Learned(Elly) + LearnedAbilities, 0);
	}

	void MakeMightyParty(FGameState& State)
	{
		const std::span<uint8> Block = State.Block();
		const auto Put16 = [](std::span<uint8> Record, std::size_t At, uint16 Value) { LittleEndian::WriteU16(Record, At, Value); };
		const auto Put32 = [](std::span<uint8> Record, std::size_t At, uint32 Value) { LittleEndian::WriteU32(Record, At, Value); };
		// Attack, defense, agility as far as a battle counts it, ether, ether defense, hit, evade.
		struct FStat
		{
			std::size_t At;
			uint8 Value;
		};
		static constexpr FStat Stats[] = {{0x58, 150}, {0x59, 150}, {0x5A, 16}, {0x5B, 150}, {0x5C, 150}, {0x5E, 99}, {0x5F, 90}};
		for (int32 Character = 0; Character < FGameState::CharacterCount; ++Character)
		{
			const std::span<uint8> Record = Block.subspan(CharacterRecord(Character), CharacterRecordSize);
			Put16(Record, 0x4C, 999);
			Put16(Record, 0x4E, 999);
			Put16(Record, 0x50, 99);
			Put16(Record, 0x52, 99);
			for (const auto& [At, Value] : Stats)
			{
				Record[At] = Value;
			}
		}
		for (int32 Gear = 0; Gear < FGameState::GearCount; ++Gear)
		{
			const std::span<uint8> Record = Block.subspan(GearRecord(Gear), GearRecordSize);
			Put16(Record, 0x38, 30000);
			Put16(Record, 0x3A, 30000);
			Record[0x3C] = 250;
			Put32(Record, 0x60, 60000);
			Put32(Record, 0x64, 60000);
			Put16(Record, 0x70, 20000);
			Put16(Record, 0x72, 20000);
		}
		// Every gear Deathblow and the three Infinity attacks a pilot learns at levels 50, 60 and 70.
		constexpr uint16 EveryGearAttack = 0x1FFE;
		constexpr std::array<int32, FGameState::CharacterCount> AbilityCounts{8, 12, 11, 10, 10, 4, 8, 8, 5, 11, 8};
		for (int32 Character = 0; Character < FGameState::CharacterCount; ++Character)
		{
			const int32 Unlearned = 16 - AbilityCounts[static_cast<std::size_t>(Character)];
			Put16(Block, Learned(Character) + LearnedAbilities, static_cast<uint16>(0xFFFF << Unlearned));
			Put16(Block, Learned(Character) + LearnedSpecials, 0xF000);
			Put16(Block, Learned(Character) + LearnedGearDeathblows, EveryGearAttack);
		}
	}

	void FStagedParty::Apply(FGameState& State) const
	{
		if (Members)
		{
			State.SetParty(*Members);
			// Joined and shown in the menus, as a map's scripts may have left only their own party so.
			for (const uint8 Character : *Members)
			{
				if (Character < FGameState::CharacterCount)
				{
					State.SetJoinedCharacters(static_cast<uint16>(State.JoinedCharacters() | 1u << Character));
					State.SetMenuCharacters(static_cast<uint16>(State.MenuCharacters() | 1u << Character));
				}
			}
		}
		for (std::size_t Slot = 0; Slot < Ride.size(); ++Slot)
		{
			State.SetPartySlotInGear(static_cast<int32>(Slot), Ride[Slot]);
		}
		for (const auto& [Character, Gear] : Gears)
		{
			State.SetCharacterGear(Character, Gear);
		}
		if (!Looks.empty())
		{
			FCharacterLooks Switched;
			for (const uint8 Character : Looks)
			{
				Switched.Switch(Character);
			}
			State.SetCharacterLooks(Switched);
		}
	}

	void FStagedParty::Apply(FGameState& State, FGameLoop* Loop) const
	{
		Apply(State);
		if (FFieldProgram* Field = Loop != nullptr ? Loop->Field() : nullptr; Field != nullptr && Members)
		{
			Field->Runtime().Context().PartyCharacters = State.Party();
		}
	}
}
