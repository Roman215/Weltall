#include "Achievements/DiscHash.h"

#include "Foundation/LittleEndian.h"
#include "Foundation/Md5.h"
#include "Media/DiscIdentification.h"
#include "Media/Iso9660.h"
#include "Media/PsxExecutable.h"

#include <algorithm>
#include <string_view>

namespace Weltall
{
	std::optional<std::string> AchievementsHash(const FIso9660& Disc)
	{
		constexpr std::string_view Mark = "PS-X EXE";
		constexpr std::size_t HeaderSize = 0x800;
		constexpr std::size_t CodeSizeOffset = 0x1C;

		FCdImage Own = Disc.Image();
		Own.UseDiscAlone();
		const TResult<FIso9660> Opened = FIso9660::Open(std::move(Own));
		if (!Opened)
		{
			return std::nullopt;
		}
		const TResult<std::string> Name = FindBootExecutable(*Opened);
		if (!Name)
		{
			return std::nullopt;
		}
		const TResult<std::vector<uint8>> Program = Opened->ReadFile(*Name);
		if (!Program || Program->size() < HeaderSize || !std::equal(Mark.begin(), Mark.end(), Program->begin()))
		{
			return std::nullopt;
		}
		// The size the header gives, not the file's: what follows the code is not hashed.
		const std::size_t Size = std::min<std::size_t>(Program->size(), HeaderSize + std::size_t{LittleEndian::ReadU32(*Program, CodeSizeOffset)});
		std::vector<uint8> Hashed(Name->begin(), Name->end());
		Hashed.insert(Hashed.end(), Program->begin(), Program->begin() + static_cast<std::ptrdiff_t>(Size));
		return Md5Hex(Hashed);
	}

	std::optional<std::string> UsaReleaseHash(const FIso9660& Disc)
	{
		const TResult<FDiscIdentity> Identity = IdentifyDisc(Disc);
		if (!Identity)
		{
			return std::nullopt;
		}
		return Identity->DiscNumber == 1 ? "1bde22c83a069c43cb32b8521bfdf7ae" : "02ba8ee8c226923babe876bdf3a8f401";
	}
}
