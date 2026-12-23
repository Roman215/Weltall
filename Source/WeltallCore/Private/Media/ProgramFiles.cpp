#include "Media/ProgramFiles.h"

#include "Formats/Lzss.h"
#include "Foundation/LittleEndian.h"
#include "Media/GameFileIndex.h"

#include <algorithm>
#include <array>
#include <optional>
#include <span>

namespace Weltall
{
	namespace
	{
		/** Memory the USA release's program holds From to End, and how far from there the Japanese release's holds the same. */
		struct FProgramBlock
		{
			uint32 From = 0;
			uint32 End = 0;
			int32 Shift = 0;
			/** Code, whose instructions make the addresses, two to each. */
			bool bCode = false;
		};

		struct FProgramFile
		{
			int32 Directory = 0;
			int32 Number = 0;
			bool bPacked = false;
			/** Where the program is loaded in each release. */
			uint32 UsaLoad = 0;
			uint32 JapaneseLoad = 0;
			std::span<const FProgramBlock> Blocks;
		};

		/** The Japanese kernel is 970h bytes shorter, and the programs of directory 1 are loaded right after it. */
		constexpr uint32 UsaModeLoad = 0x8006FAF0;
		constexpr uint32 JapaneseModeLoad = 0x8006F180;
		constexpr uint32 MenuLoad = 0x801C5000;
		constexpr uint32 BattleEventLoad = 0x801E5000;
		constexpr uint32 BattleSetupLoad = 0x801E4000;
		constexpr uint32 KernelLoad = 0x80010000;

		/** The file index, the battle's marker, the tables. */
		constexpr std::array<FProgramBlock, 4> KernelBlocks{{
			{0x80010000, 0x80018084, 0}, {0x8001C76C, 0x8001C8DC, -0x174}, {0x8004F340, 0x80050238, -0x95C}, {0x80050824, 0x800591C0, -0x960},
		}};
		/** The texts, the code that names them, the tables. */
		constexpr std::array<FProgramBlock, 8> BattlingBlocks{{
			{0x8006FAF0, 0x80070670, -0x970}, {0x800729EC, 0x80072B00, -0x9C8, true}, {0x8007530C, 0x80075330, -0x9F4, true},
			{0x80075524, 0x80076770, -0xA4C, true}, {0x8007A450, 0x80083DA4, -0x9AC, true}, {0x80090040, 0x80090FA8, -0x9BC},
			{0x80090FAC, 0x80091038, -0x9C0}, {0x8009103C, 0x80092950, -0x9C4},
		}};
		constexpr std::array<FProgramBlock, 2> FieldBlocks{{{0x800AD000, 0x800AEA28, -0xB28}, {0x800AEA2C, 0x800AF5E8, -0xB2C}}};
		/** The one place of the code is a byte the program reads as an empty slot's gear. */
		constexpr std::array<FProgramBlock, 3> WorldMapBlocks{{
			{0x80070400, 0x80070800, -0x970}, {0x80077C98, 0x80077CA4, -0xC18}, {0x80099E00, 0x8009BBB6, -0xC18},
		}};
		constexpr std::array<FProgramBlock, 2> BattleBlocks{{{0x800C2060, 0x800C3440, -0x880}, {0x800C34B4, 0x800C3A70, -0x8C8}}};
		constexpr std::array<FProgramBlock, 1> MenuMainBlocks{{{0x801E96C0, 0x801EA720, -0x1B8}}};
		constexpr std::array<FProgramBlock, 1> MenuMemberBlocks{{{0x801CB078, 0x801CB59C, -0x14}}};
		constexpr std::array<FProgramBlock, 1> MenuNameBlocks{{{0x801CBD80, 0x801CC134, -0x98}}};
		constexpr std::array<FProgramBlock, 1> MenuShopBlocks{{{0x801D1C00, 0x801D2264, 0xB4}}};
		constexpr std::array<FProgramBlock, 1> MenuGearBlocks{{{0x801D6980, 0x801D90A0, 0x3C}}};

		constexpr std::array<FProgramBlock, 1> BattleEventBlocks{{{0x801E9B5C, 0x801E9C10, -0x60}}};
		constexpr std::array<FProgramBlock, 1> BattleSetupBlocks{{{0x801E95BC, 0x801E963C, 0xA8}}};

		/** The programs by EProgramFile. */
		constexpr std::array<FProgramFile, 11> Programs{{
			{1, 13, true, UsaModeLoad, JapaneseModeLoad, BattlingBlocks},
			{1, 14, true, UsaModeLoad, JapaneseModeLoad, FieldBlocks},
			{1, 15, true, UsaModeLoad, JapaneseModeLoad, WorldMapBlocks},
			{1, 16, true, UsaModeLoad, JapaneseModeLoad, BattleBlocks},
			{16, 5, false, MenuLoad, MenuLoad, MenuMainBlocks},
			{16, 6, false, MenuLoad, MenuLoad, MenuMemberBlocks},
			{16, 8, false, MenuLoad, MenuLoad, MenuNameBlocks},
			{16, 9, false, MenuLoad, MenuLoad, MenuShopBlocks},
			{16, 10, false, MenuLoad, MenuLoad, MenuGearBlocks},
			{32, 1, false, BattleEventLoad, BattleEventLoad, BattleEventBlocks},
			{12, 4, false, BattleSetupLoad, BattleSetupLoad, BattleSetupBlocks},
		}};

		constexpr uint32 LoadUpper = 0x0F;
		constexpr uint32 AddImmediate = 0x09;
		constexpr uint32 OrImmediate = 0x0D;
		/** How far after the upper half of an address the code adds the lower. */
		constexpr std::size_t AddressReach = 8;

		/** Where the USA's program holds what the Japanese one holds at Address; none outside the blocks. */
		std::optional<uint32> UsaPlace(std::span<const FProgramBlock> Blocks, uint32 Address)
		{
			for (const FProgramBlock& Block : Blocks)
			{
				const uint32 Place = Address - static_cast<uint32>(Block.Shift);
				if (Place >= Block.From && Place < Block.End)
				{
					return Place;
				}
			}
			return std::nullopt;
		}

		void MovePointers(std::vector<uint8>& Bytes, std::size_t From, std::size_t End, std::span<const FProgramBlock> Blocks)
		{
			for (std::size_t At = From; At + 4 <= End; At += 4)
			{
				if (const std::optional<uint32> Place = UsaPlace(Blocks, LittleEndian::ReadU32(Bytes, At)))
				{
					LittleEndian::WriteU32(Bytes, At, *Place);
				}
			}
		}

		/** The addresses the code makes from an upper half (lui) and the lower one next added to it. */
		void MoveCodeAddresses(std::vector<uint8>& Bytes, std::size_t From, std::size_t End, std::span<const FProgramBlock> Blocks)
		{
			for (std::size_t At = From; At + 4 <= End; At += 4)
			{
				const uint32 Upper = LittleEndian::ReadU32(Bytes, At);
				if (Upper >> 26 != LoadUpper)
				{
					continue;
				}
				for (std::size_t Step = 1; Step <= AddressReach && At + 4 * Step + 4 <= End; ++Step)
				{
					const uint32 Lower = LittleEndian::ReadU32(Bytes, At + 4 * Step);
					const uint32 Op = Lower >> 26;
					if ((Op != AddImmediate && Op != OrImmediate) || (Lower >> 21 & 31) != (Upper >> 16 & 31))
					{
						continue;
					}
					const uint32 Half = Lower & 0xFFFF;
					const uint32 Signed = Op == AddImmediate && (Half & 0x8000) != 0 ? Half | 0xFFFF0000 : Half;
					if (const std::optional<uint32> Place = UsaPlace(Blocks, (Upper << 16) + Signed))
					{
						const uint32 Carry = Op == AddImmediate && (*Place & 0x8000) != 0 ? 1 : 0;
						LittleEndian::WriteU32(Bytes, At, (Upper & 0xFFFF0000) | ((*Place >> 16) + Carry));
						LittleEndian::WriteU32(Bytes, At + 4 * Step, (Lower & 0xFFFF0000) | (*Place & 0xFFFF));
					}
					break;
				}
			}
		}

		std::vector<uint8> CopyBlocks(std::span<const uint8> Japanese, std::span<const FProgramBlock> Blocks, uint32 UsaLoad, uint32 JapaneseLoad)
		{
			std::vector<uint8> Out(Blocks.back().End - UsaLoad, 0);
			for (const FProgramBlock& Block : Blocks)
			{
				const std::size_t Source = Block.From + static_cast<uint32>(Block.Shift) - JapaneseLoad;
				const std::size_t Size = Block.End - Block.From;
				if (Source < Japanese.size())
				{
					std::ranges::copy(Japanese.subspan(Source, std::min(Size, Japanese.size() - Source)), Out.begin() + (Block.From - UsaLoad));
				}
			}
			return Out;
		}
	}

	std::vector<uint8> LaidOutAsUsa(EProgramFile Program, const std::vector<uint8>& Japanese)
	{
		const FProgramFile& File = Programs[static_cast<std::size_t>(Program)];
		std::vector<uint8> Out = CopyBlocks(Japanese, File.Blocks, File.UsaLoad, File.JapaneseLoad);
		for (const FProgramBlock& Block : File.Blocks)
		{
			const auto Move = Block.bCode ? MoveCodeAddresses : MovePointers;
			Move(Out, Block.From - File.UsaLoad, Block.End - File.UsaLoad, File.Blocks);
		}
		return Out;
	}

	std::vector<uint8> KernelLaidOutAsUsa(const std::vector<uint8>& Japanese)
	{
		return CopyBlocks(Japanese, KernelBlocks, KernelLoad, KernelLoad);
	}

	TResult<std::vector<uint8>> ReadProgramFile(const FCdImage& Image, const FGameFileIndex& Index, EProgramFile Program)
	{
		const FProgramFile& File = Programs[static_cast<std::size_t>(Program)];
		const FIndexRecord* Record = Index.Find(File.Directory, File.Number);
		if (Record == nullptr || !Record->IsFile())
		{
			return MakeError("the disc lacks the program " + std::to_string(File.Directory) + "/" + std::to_string(File.Number));
		}
		TResult<std::vector<uint8>> Bytes = ReadFileSectors(Image, *Record);
		if (Bytes && File.bPacked)
		{
			Bytes = UnpackLzss(*Bytes);
		}
		if (Bytes && Index.IsJapanese())
		{
			return LaidOutAsUsa(Program, *Bytes);
		}
		return Bytes;
	}
}
