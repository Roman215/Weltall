#include "Battle/IdsFighter.h"

#include "Battle/BattleIdsForm.h"
#include "Battle/BattleTables.h"
#include "Foundation/LittleEndian.h"
#include "Game/CharacterLooks.h"
#include "Media/GameFileIndex.h"
#include "Text/MesResident.h"

#include <algorithm>
#include <utility>

namespace Weltall
{
	namespace
	{
		/** The mod's program, in place of a gear's file the battle never asks for. */
		constexpr int32 ProgramDirectory = 42;
		constexpr int32 ProgramFile = 62;
		constexpr std::size_t RecordSize = FBattleCommand::RecordSize;
		constexpr std::size_t TableSize = FBattleTables::CharacterCommandCount * RecordSize;
		/** Fei's commands that are Id's too. */
		constexpr std::size_t SharedCommands = 13;
		/** After the table: his figures, then on the second disc where the names go and how many bytes, and the names. */
		constexpr std::size_t FiguresSize = 8;
		constexpr std::size_t NamesHeader = 8;
		/** The names' table without its count, which its offsets include. */
		constexpr std::size_t CountSize = 4;

		FBattleCommand CommandOf(std::span<const uint8> Table, std::size_t Number)
		{
			return FBattleCommand::FromRecord(Table.subspan(Number * RecordSize).first<RecordSize>());
		}

		void ReadNames(std::span<const uint8> Bytes, std::array<std::vector<uint8>, FIdsFighter::DeathblowCount>& Names)
		{
			if (Bytes.size() < Names.size() * 2)
			{
				return;
			}
			for (std::size_t Name = 0; Name < Names.size(); ++Name)
			{
				const std::size_t Offset = LittleEndian::ReadU16(Bytes, Name * 2);
				if (Offset < CountSize || Offset - CountSize >= Bytes.size())
				{
					Names = {};
					return;
				}
				const std::span<const uint8> Rest = Bytes.subspan(Offset - CountSize);
				const auto End = std::find(Rest.begin(), Rest.end(), uint8{0});
				Names[Name].assign(Rest.begin(), End);
				Names[Name].push_back(0);
			}
		}
	}

	bool FIdsFighter::HasEffect(uint8 Code) const
	{
		return std::any_of(Attacks.begin(), Attacks.end(), [Code](const FBattleCommand& Attack)
			{ return (Attack.Flags & BattleCommandFlags::OwnAnimation) != 0 && Attack.Animation == Code; });
	}

	std::optional<FIdsFighter> FIdsFighter::Parse(std::span<const uint8> Program, std::span<const uint8> FeisTable)
	{
		if (FeisTable.size() < TableSize)
		{
			return std::nullopt;
		}
		const std::span<const uint8> Shared = FeisTable.first(SharedCommands * RecordSize);
		const auto Found = std::search(Program.begin(), Program.end(), Shared.begin(), Shared.end());
		const std::span<const uint8> Table = Program.subspan(static_cast<std::size_t>(Found - Program.begin()));
		if (Table.size() < TableSize)
		{
			return std::nullopt;
		}
		FIdsFighter Id;
		for (std::size_t Attack = 0; Attack < AttackCount; ++Attack)
		{
			Id.Attacks[Attack] = CommandOf(Table, Attack);
		}
		constexpr std::size_t NamesAt = TableSize + FiguresSize + NamesHeader;
		if (Table.size() > NamesAt)
		{
			ReadNames(Table.subspan(NamesAt), Id.Names);
		}
		return Id;
	}

	TResult<std::optional<FIdsFighter>> FIdsFighter::Load(const FCdImage& Image, const FGameFileIndex& Index, std::span<const uint8> FeisTable)
	{
		if (FeisTable.size() < TableSize || !BattleIdsForm::IsModsChange(CommandOf(FeisTable, BattleIdsForm::ModsCommand)))
		{
			return std::optional<FIdsFighter>{};
		}
		const FIndexRecord* Record = Index.Find(ProgramDirectory, ProgramFile);
		if (Record == nullptr || !Record->IsFile())
		{
			return std::optional<FIdsFighter>{};
		}
		const TResult<std::vector<uint8>> Program = ReadFileBytes(Image, *Record);
		if (!Program)
		{
			return Program.Error();
		}
		return Parse(*Program, FeisTable);
	}

	std::optional<FError> FIdsFighter::TakeNames(const FCdImage& Image, const FGameFileIndex& Index)
	{
		const TResult<FMesNameTables> Tables = LoadNameTables(Image, Index);
		if (!Tables)
		{
			return Tables.Error();
		}
		for (std::size_t Name = 0; Name < Names.size(); ++Name)
		{
			if (Names[Name].empty())
			{
				const std::span<const uint8> Own = Tables->String(FCharacterLooks::GrownEmeralda, static_cast<int32>(Name));
				Names[Name].assign(Own.begin(), std::find(Own.begin(), Own.end(), uint8{0}));
				Names[Name].push_back(0);
			}
		}
		return std::nullopt;
	}
}
