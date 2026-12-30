#include "Text/MesResident.h"

#include "Formats/Lzss.h"
#include "Foundation/LittleEndian.h"
#include "Foundation/Sha1.h"
#include "Media/CdImage.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Text/MesFontSheet.h"
#include "Text/MessageOverrides.h"
#include "Text/MessageTableIds.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace Weltall
{
	namespace
	{
		/** Where the kernel keeps them (both discs of the USA release). */
		constexpr int32 ResidentDirectory = 1;
		constexpr int32 FontFile = 6;
		constexpr int32 NameTablesFile = 7;
		constexpr uint32 BoxGlyphAddress = 0x800501D0;
		constexpr uint32 TextClutAddress = 0x80050190;
		/** The kernel's load of a number's one-byte character from the glyph map, by its offset past the entry of the digit or sign. */
		constexpr uint32 NumberGlyphAddress = 0x80033B10;
		constexpr uint32 NumberGlyphLoad = 0x90420000;
		/**
		 * The French translation's message code, from its glyph widths' routine to the end of their table (one byte of
		 * pixels per code from the font's first), and its SHA-1 in all four of its executables.
		 */
		constexpr uint32 VariableWidthCodeAddress = 0x80034F98;
		constexpr uint32 VariableWidthCodeEnd = 0x8003569C;
		constexpr std::string_view VariableWidthCode = "dfa6e69621c222f6fb2ff7a6b85496da41e32745";
		constexpr uint32 VariableWidthsAddress = 0x800355CC;

		/** The executable's widths of a variable-width font, as its program reads them for every code; none for the game's own program. */
		/** A variable-width font's advances by code, and the widths its glyphs are drawn with. */
		struct FVariableWidths
		{
			std::array<uint8, 256> Advances{};
			std::array<uint8, 256> Drawn{};
		};

		std::optional<FVariableWidths> VariableWidths(const FPsxExecutable& Executable, uint32 FirstCode)
		{
			const std::span<const uint8> Code = Executable.Read(VariableWidthCodeAddress, VariableWidthCodeEnd - VariableWidthCodeAddress);
			const std::span<const uint8> Table = Executable.Read(VariableWidthsAddress - FirstCode, 256);
			// The drawing takes a code's distance from the first as 16 bits: below it, 64 KB on.
			const std::span<const uint8> Below = Executable.Read(VariableWidthsAddress + 0x10000 - FirstCode, FirstCode);
			if (Code.empty() || Table.empty() || Below.size() != FirstCode || FSha1::ToHex(FSha1::Hash(Code)) != VariableWidthCode)
			{
				return std::nullopt;
			}
			FVariableWidths Widths;
			std::copy(Table.begin(), Table.end(), Widths.Advances.begin());
			Widths.Drawn = Widths.Advances;
			std::copy(Below.begin(), Below.end(), Widths.Drawn.begin());
			return Widths;
		}

		TResult<std::vector<uint8>> ReadPacked(const FCdImage& Image, const FGameFileIndex& Index, int32 Number)
		{
			const FIndexRecord* Record = Index.Find(ResidentDirectory, Number);
			if (Record == nullptr)
			{
				return MakeError("the disc lacks file " + std::to_string(Number) + " of directory 1");
			}
			const TResult<std::vector<uint8>> Sectors = ReadFileSectors(Image, *Record);
			if (!Sectors)
			{
				return Sectors.Error();
			}
			return UnpackLzss(*Sectors);
		}

		/**
		 * The font's file as the game uses it. The disc's own (Stock) copied into the external assets is no font of the
		 * player's: it leaves a mod's in place, whose script draws characters of its own with some of the same codes.
		 */
		TResult<std::vector<uint8>> ReadFont(const FCdImage& Image, const FGameFileIndex& Index, const std::vector<uint8>& Stock)
		{
			TResult<std::vector<uint8>> Used = ReadPacked(Image, Index, FontFile);
			if (!Used || *Used != Stock)
			{
				return Used;
			}
			const FCdImage WithoutAssets = Image;
			WithoutAssets.SetAssetStore(nullptr);
			return ReadPacked(WithoutAssets, Index, FontFile);
		}

		/** The name tables' file with the player's names in place: a table they change goes after the file's end, its offset moved there. */
		void ApplyNameOverrides(const FCdImage& Image, std::vector<uint8>& File)
		{
			const uint32 Count = File.size() >= 4 ? LittleEndian::ReadU32(File, 0) : 0;
			for (uint32 Table = 0; Table < Count && 4 + 4 * (static_cast<std::size_t>(Table) + 1) <= File.size(); ++Table)
			{
				const uint32 Offset = LittleEndian::ReadU32(File, 4 + 4 * static_cast<std::size_t>(Table));
				if (static_cast<int32>(Table) == FMesNameTables::GlyphMapTable || Offset >= File.size())
				{
					continue;
				}
				std::optional<FAppliedMessages> Applied = ApplyMessageOverrides(Image, MessageTables::Names(static_cast<int32>(Table)),
					std::span<const uint8>(File).subspan(Offset), EMessageWindows::Program);
				if (Applied)
				{
					const uint32 End = static_cast<uint32>(File.size());
					File.insert(File.end(), Applied->Table.begin(), Applied->Table.end());
					LittleEndian::WriteU32(File, 4 + 4 * static_cast<std::size_t>(Table), End);
				}
			}
		}
	}

	namespace
	{
		/** Where in the glyph map a number's one-byte characters start (FMesNameTables::NumberGlyphEntry); 0 for another release's kernel. */
		int32 NumberGlyphsStart(const FPsxExecutable& Executable)
		{
			const std::span<const uint8> Load = Executable.Read(NumberGlyphAddress, 4);
			const uint32 Instruction = Load.size() == 4 ? LittleEndian::ReadU32(Load, 0) : 0;
			return (Instruction & 0xFFFF0000) == NumberGlyphLoad ? static_cast<int32>(Instruction & 0xFFFF) / 2 : 0;
		}
	}

	TResult<FMesNameTables> LoadNameTables(const FCdImage& Image, const FGameFileIndex& Index)
	{
		TResult<std::vector<uint8>> Names = ReadPacked(Image, Index, NameTablesFile);
		if (!Names)
		{
			return Names.Error();
		}
		return FMesNameTables::Parse(std::move(*Names));
	}

	TResult<FMesResident> LoadMesResident(const FCdImage& Image, const FGameFileIndex& Index, const FPsxExecutable& Executable)
	{
		const FCdImage Alone = Image;
		Alone.UseDiscAlone();
		const TResult<std::vector<uint8>> Stock = ReadPacked(Alone, Index, FontFile);
		if (!Stock)
		{
			return Stock.Error();
		}
		const TResult<std::vector<uint8>> Font = ReadFont(Image, Index, *Stock);
		if (!Font)
		{
			return Font.Error();
		}
		TResult<std::vector<uint8>> Names = ReadPacked(Image, Index, NameTablesFile);
		if (!Names)
		{
			return Names.Error();
		}
		ApplyNameOverrides(Image, *Names);
		const std::span<const uint8> Box = Executable.Read(BoxGlyphAddress, FMesFont::GlyphBytes);
		TResult<FMesFont> ParsedFont = FMesFont::Parse(*Font, Box);
		if (!ParsedFont)
		{
			return ParsedFont.Error();
		}
		if (Index.IsRussian())
		{
			ParsedFont->SetEncoding(FMesEncoding::Russian());
		}
		if (const std::optional<FVariableWidths> Widths = VariableWidths(Executable, ParsedFont->FirstGlyphCode()))
		{
			ParsedFont->SetVariableWidths(Widths->Advances, Widths->Drawn);
		}
		if (const std::shared_ptr<const FMesFontSheet> Sheet = Image.FontSheet())
		{
			const TResult<FMesFont> StockFont = FMesFont::Parse(*Stock, Box);
			if (!StockFont)
			{
				return StockFont.Error();
			}
			Sheet->DrawInto(*ParsedFont, *StockFont);
		}
		TResult<FMesNameTables> ParsedNames = FMesNameTables::Parse(std::move(*Names));
		if (!ParsedNames)
		{
			return ParsedNames.Error();
		}
		ParsedNames->SetNumberGlyphsStart(NumberGlyphsStart(Executable));
		const std::span<const uint8> Clut = Executable.Read(TextClutAddress, 64);
		if (Clut.size() != 64)
		{
			return MakeError("the executable lacks the text's CLUTs");
		}
		FMesResident Resident{std::move(*ParsedFont), std::move(*ParsedNames), {}};
		for (std::size_t Colour = 0; Colour < Resident.TextClut.size(); ++Colour)
		{
			Resident.TextClut[Colour] = LittleEndian::ReadU16(Clut, 2 * Colour);
		}
		return Resident;
	}
}
