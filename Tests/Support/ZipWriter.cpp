#include "Support/ZipWriter.h"

#include "Foundation/Crc32.h"

namespace Weltall::Testing
{
	namespace
	{
		void Put(std::vector<uint8>& Out, uint64 Value, std::size_t Count)
		{
			for (std::size_t Byte = 0; Byte < Count; ++Byte)
			{
				Out.push_back(static_cast<uint8>(Value >> (8 * Byte)));
			}
		}

		void Put(std::vector<uint8>& Out, std::string_view Text)
		{
			Out.insert(Out.end(), Text.begin(), Text.end());
		}
	}

	std::vector<uint8> MakeZip(const std::vector<FZipped>& Files, bool bLarge, std::string_view Comment)
	{
		std::vector<uint8> Out;
		std::vector<uint8> List;
		for (const FZipped& File : Files)
		{
			const std::vector<uint8>& Kept = File.Method == 0 ? File.Bytes : File.Packed;
			const std::size_t At = Out.size();
			Put(Out, 0x04034B50, 4);
			Put(Out, 20, 2);
			Put(Out, File.Flags, 2);
			Put(Out, File.Method, 2);
			Put(Out, 0, 4);
			Put(Out, Crc32(File.Bytes), 4);
			Put(Out, Kept.size(), 4);
			Put(Out, File.Bytes.size(), 4);
			Put(Out, File.Name.size(), 2);
			// A field only the file's own header has: its bytes begin past it.
			Put(Out, 6, 2);
			Put(Out, File.Name);
			Put(Out, 0x7777, 2);
			Put(Out, 2, 2);
			Put(Out, 0, 2);
			Out.insert(Out.end(), Kept.begin(), Kept.end());

			Put(List, 0x02014B50, 4);
			Put(List, 20, 2);
			Put(List, 20, 2);
			Put(List, File.Flags, 2);
			Put(List, File.Method, 2);
			Put(List, 0, 4);
			Put(List, Crc32(File.Bytes), 4);
			Put(List, bLarge ? 0xFFFFFFFF : Kept.size(), 4);
			Put(List, bLarge ? 0xFFFFFFFF : File.Bytes.size(), 4);
			Put(List, File.Name.size(), 2);
			Put(List, bLarge ? 34 : 0, 2);
			Put(List, 0, 2);
			Put(List, 0, 8);
			Put(List, bLarge ? 0xFFFFFFFF : At, 4);
			Put(List, File.Name);
			if (bLarge)
			{
				Put(List, 0x7777, 2);
				Put(List, 2, 2);
				Put(List, 0, 2);
				Put(List, 1, 2);
				Put(List, 24, 2);
				Put(List, File.Bytes.size(), 8);
				Put(List, Kept.size(), 8);
				Put(List, At, 8);
			}
		}
		const std::size_t ListAt = Out.size();
		Out.insert(Out.end(), List.begin(), List.end());
		if (bLarge)
		{
			const std::size_t EndAt = Out.size();
			Put(Out, 0x06064B50, 4);
			Put(Out, 44, 8);
			Put(Out, 45, 2);
			Put(Out, 45, 2);
			Put(Out, 0, 8);
			Put(Out, Files.size(), 8);
			Put(Out, Files.size(), 8);
			Put(Out, List.size(), 8);
			Put(Out, ListAt, 8);
			Put(Out, 0x07064B50, 4);
			Put(Out, 0, 4);
			Put(Out, EndAt, 8);
			Put(Out, 1, 4);
		}
		Put(Out, 0x06054B50, 4);
		Put(Out, 0, 4);
		Put(Out, bLarge ? 0xFFFF : Files.size(), 2);
		Put(Out, bLarge ? 0xFFFF : Files.size(), 2);
		Put(Out, bLarge ? 0xFFFFFFFF : List.size(), 4);
		Put(Out, bLarge ? 0xFFFFFFFF : ListAt, 4);
		Put(Out, Comment.size(), 2);
		Put(Out, Comment);
		return Out;
	}
}
