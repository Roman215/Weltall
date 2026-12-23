#include "Foundation/LittleEndian.h"
#include "Media/GameFileIndex.h"
#include "Media/ProgramFiles.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <memory>
#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	struct FDisc
	{
		explicit FDisc(const FIso9660& InDisc) : Disc(InDisc)
		{
			auto Read = ReadBootExecutable(Disc);
			REQUIRE(Read);
			Executable = std::make_unique<FPsxExecutable>(std::move(*Read));
			auto ReadIndex = FGameFileIndex::Read(*Executable);
			REQUIRE(ReadIndex);
			Index = std::move(*ReadIndex);
		}

		const FIso9660& Disc;
		std::unique_ptr<FPsxExecutable> Executable;
		FGameFileIndex Index;
	};

	/** The stretches of [From, End) whose words differ in the two programs, but for the pointers both have (their code lies elsewhere). */
	std::string Differences(const std::vector<uint8>& Usa, const std::vector<uint8>& Japanese, uint32 Load, uint32 From, uint32 End)
	{
		const auto IsPointer = [](uint32 Word) { return Word >= 0x80010000 && Word < 0x80200000; };
		std::string Found;
		const auto Hex = [](uint32 Value) {
			std::string Text;
			for (int32 Shift = 28; Shift >= 0; Shift -= 4)
			{
				Text += "0123456789ABCDEF"[Value >> Shift & 15];
			}
			return Text;
		};
		uint32 Started = 0;
		for (uint32 At = From; At <= End; At += 4)
		{
			bool bDiffers = false;
			if (At < End)
			{
				const uint32 Ours = LittleEndian::ReadU32(Usa, At - Load);
				const uint32 Theirs = LittleEndian::ReadU32(Japanese, At - Load);
				bDiffers = Ours != Theirs && !(IsPointer(Ours) && IsPointer(Theirs));
			}
			if (bDiffers && Started == 0)
			{
				Started = At;
			}
			else if (!bDiffers && Started != 0)
			{
				Found += (Found.empty() ? "" : " ") + Hex(Started) + "-" + Hex(At);
				Started = 0;
			}
		}
		return Found;
	}
}

TEST_CASE("The Japanese release's programs hold the USA release's tables where the port reads them", "[Media][Content][Japanese]")
{
	REQUIRE_DISC(UsaIso, EDiscRelease::UsaDisc1);
	REQUIRE_DISC(JapaneseIso, EDiscRelease::JapanDisc1);
	const FDisc Usa(*UsaIso);
	const FDisc Japanese(*JapaneseIso);
	CHECK_FALSE(Usa.Index.IsJapanese());
	REQUIRE(Japanese.Index.IsJapanese());

	// What differs is the release's own: the attack prompts, the results' labels and the combo's places in the battle,
	// the arcs and labels of the menus, the name's grid. The single words are the unused ends of shorter tables.
	struct FTables
	{
		EProgramFile Program;
		uint32 Load;
		uint32 From;
		uint32 End;
		const char* Differences;
	};
	constexpr FTables Tables[] = {
		{EProgramFile::Field, 0x8006FAF0, 0x800ADA30, 0x800AEA28, ""},
		{EProgramFile::Field, 0x8006FAF0, 0x800AEA2C, 0x800AF5E8, ""},
		{EProgramFile::WorldMap, 0x8006FAF0, 0x800704DC, 0x800704FC, ""},
		{EProgramFile::WorldMap, 0x8006FAF0, 0x8009A100, 0x8009BBB4, "8009A694-8009A698 8009A6BC-8009A6C0 8009A754-8009A758 8009B1A8-8009B1AC"},
		{EProgramFile::Battle, 0x8006FAF0, 0x800C2060, 0x800C3440, 
		 "800C2460-800C2464 800C2468-800C246C 800C2470-800C2474 800C2478-800C247C 800C2480-800C2484 800C2488-800C248C "
		 "800C2490-800C2494 800C2498-800C249C 800C2E8C-800C2EAC 800C2EB0-800C2ECC 800C2ED0-800C2EEC 800C2EF0-800C2EF4 "
		 "800C2EF8-800C2EFC 800C2F00-800C2F04 800C2F08-800C2F0C 800C3268-800C3274 800C3284-800C3294 800C33F0-800C3400"},
		{EProgramFile::Battle, 0x8006FAF0, 0x800C34B4, 0x800C3A70, "800C34D8-800C34DC 800C35D4-800C35D8 800C3780-800C3784 800C37C8-800C37CC 800C37E4-800C37E8"},
		{EProgramFile::Battling, 0x8006FAF0, 0x80090F38, 0x80090F58, ""},
		{EProgramFile::Battling, 0x8006FAF0, 0x80091080, 0x80092950, "8009122C-80091230 800925D0-800925D4"},
		{EProgramFile::MenuMain, 0x801C5000, 0x801E96C0, 0x801EA5E8, 
		 "801E97EC-801E97F0 801E9A2C-801E9A58 801E9AB0-801E9AB4 801E9ABC-801E9AC0 801E9B84-801E9B88 801E9B90-801E9B94 "
		 "801E9BAC-801E9BB4 801E9BE4-801E9BE8 801E9BF0-801E9BF4 801E9C0C-801E9C10 801E9D30-801E9D34 801E9E4C-801E9E58 "
		 "801E9F78-801E9F80 801EA374-801EA394 801EA3B0-801EA3D0 801EA410-801EA430"},
		{EProgramFile::MenuMember, 0x801C5000, 0x801CB190, 0x801CB598, ""},
		{EProgramFile::MenuName, 0x801C5000, 0x801CBEC0, 0x801CC130, "801CBEC0-801CBF94"},
		{EProgramFile::MenuShop, 0x801C5000, 0x801D1F54, 0x801D2264, "801D1FCC-801D1FD4 801D21BC-801D21CC"},
		{EProgramFile::MenuGear, 0x801C5000, 0x801D6980, 0x801D9090, "801D6A20-801D6A2C 801D6C20-801D6C44"},
		{EProgramFile::BattleEvent, 0x801E5000, 0x801E9B5C, 0x801E9C10, ""},
		// Its last word is the first column in the lower half, and past the tables in the upper.
		{EProgramFile::BattleSetup, 0x801E4000, 0x801E95BC, 0x801E963C, "801E9638-801E963C"},
	};
	for (const FTables& Table : Tables)
	{
		CAPTURE(static_cast<int32>(Table.Program), Table.From);
		const auto Ours = ReadProgramFile(Usa.Disc.Image(), Usa.Index, Table.Program);
		const auto Theirs = ReadProgramFile(Japanese.Disc.Image(), Japanese.Index, Table.Program);
		REQUIRE(Ours);
		REQUIRE(Theirs);
		CHECK(Differences(*Ours, *Theirs, Table.Load, Table.From, Table.End) == Table.Differences);
	}
}
