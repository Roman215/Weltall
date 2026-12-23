#include "Foundation/ZipArchive.h"

#include "Chd/ChdInflate.h"
#include "Foundation/Crc32.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <functional>

namespace Weltall
{
	namespace
	{
		using LittleEndian::ReadU16;
		using LittleEndian::ReadU32;

		uint64 ReadU64(std::span<const uint8> Bytes, std::size_t Offset)
		{
			return ReadU32(Bytes, Offset) | static_cast<uint64>(ReadU32(Bytes, Offset + 4)) << 32;
		}

		constexpr uint32 LocalHeader = 0x04034B50;
		constexpr uint32 ListEntry = 0x02014B50;
		constexpr uint32 EndOfList = 0x06054B50;
		constexpr uint32 EndOfList64 = 0x06064B50;
		constexpr uint32 EndOfList64Locator = 0x07064B50;
		constexpr std::size_t LocalHeaderBytes = 30;
		constexpr std::size_t ListEntryBytes = 46;
		constexpr std::size_t EndOfListBytes = 22;
		constexpr std::size_t EndOfList64Bytes = 56;
		constexpr std::size_t LocatorBytes = 20;
		/** The longest comment an archive may end with, after which its end record lies. */
		constexpr std::size_t MostCommentBytes = 0xFFFF;
		constexpr uint32 In64 = 0xFFFFFFFF;
		constexpr uint16 Extra64 = 0x0001;
		constexpr uint16 EncryptedFlag = 1;
		constexpr uint16 Stored = 0;
		constexpr uint16 Deflated = 8;
		/** The most a list of files may take: a hundred times what the largest texture packs have. */
		constexpr uint64 MostListBytes = 1024ull * 1024 * 1024;

		struct FList
		{
			uint64 Offset = 0;
			uint64 Size = 0;
			uint64 Count = 0;
		};

		std::optional<FList> FindList(const IByteSource& Source)
		{
			const uint64 Size = Source.Size();
			if (Size < EndOfListBytes)
			{
				return std::nullopt;
			}
			std::vector<uint8> Tail(static_cast<std::size_t>(std::min<uint64>(Size, EndOfListBytes + MostCommentBytes)));
			const uint64 TailAt = Size - Tail.size();
			if (!Source.Read(TailAt, Tail))
			{
				return std::nullopt;
			}
			std::size_t At = Tail.size() - EndOfListBytes;
			while (ReadU32(Tail, At) != EndOfList || At + EndOfListBytes + ReadU16(Tail, At + 20) > Tail.size())
			{
				if (At-- == 0)
				{
					return std::nullopt;
				}
			}
			FList List{ReadU32(Tail, At + 16), ReadU32(Tail, At + 12), ReadU16(Tail, At + 10)};
			const uint64 EndAt = TailAt + At;
			if ((List.Offset == In64 || List.Size == In64 || List.Count == 0xFFFF) && EndAt >= LocatorBytes)
			{
				std::vector<uint8> Locator(LocatorBytes);
				std::vector<uint8> End(EndOfList64Bytes);
				if (Source.Read(EndAt - LocatorBytes, Locator) && ReadU32(Locator, 0) == EndOfList64Locator)
				{
					if (!Source.Read(ReadU64(Locator, 8), End) || ReadU32(End, 0) != EndOfList64)
					{
						return std::nullopt;
					}
					List = {ReadU64(End, 48), ReadU64(End, 40), ReadU64(End, 32)};
				}
			}
			if (List.Size > MostListBytes || List.Offset > Size || List.Size > Size - List.Offset)
			{
				return std::nullopt;
			}
			return List;
		}
	}

	TResult<std::shared_ptr<const FZipArchive>> FZipArchive::Open(std::shared_ptr<const IByteSource> Source)
	{
		const std::optional<FList> List = FindList(*Source);
		if (!List)
		{
			return MakeError("not a whole zip file");
		}
		std::vector<uint8> Bytes(static_cast<std::size_t>(List->Size));
		if (!Source->Read(List->Offset, Bytes))
		{
			return MakeError("its list of files cannot be read");
		}
		const auto Archive = std::make_shared<FZipArchive>();
		Archive->Source = std::move(Source);
		Archive->Entries.reserve(static_cast<std::size_t>(std::min<uint64>(List->Count, Bytes.size() / ListEntryBytes)));
		for (std::size_t At = 0; At + ListEntryBytes <= Bytes.size() && ReadU32(Bytes, At) == ListEntry;)
		{
			const std::size_t NameLength = ReadU16(Bytes, At + 28);
			const std::size_t ExtraLength = ReadU16(Bytes, At + 30);
			const std::size_t Next = At + ListEntryBytes + NameLength + ExtraLength + ReadU16(Bytes, At + 32);
			if (Next > Bytes.size())
			{
				return MakeError("its list of files is damaged");
			}
			FEntry Entry;
			Entry.Crc = ReadU32(Bytes, At + 16);
			Entry.PackedSize = ReadU32(Bytes, At + 20);
			Entry.Size = ReadU32(Bytes, At + 24);
			Entry.Header = ReadU32(Bytes, At + 42);
			const uint16 Method = ReadU16(Bytes, At + 10);
			const bool bEncrypted = (ReadU16(Bytes, At + 8) & EncryptedFlag) != 0;
			const char* Name = reinterpret_cast<const char*>(&Bytes[At] + ListEntryBytes);
			// The fields that do not fit 32 bits lie in the zip64 extra field, in this order, each only where it did not.
			for (std::size_t Extra = At + ListEntryBytes + NameLength, End = Extra + ExtraLength; Extra + 4 <= End;)
			{
				const std::size_t Length = ReadU16(Bytes, Extra + 2);
				const std::size_t Body = Extra + 4;
				if (ReadU16(Bytes, Extra) == Extra64)
				{
					std::size_t Value = Body;
					for (uint64* Field : {&Entry.Size, &Entry.PackedSize, &Entry.Header})
					{
						if (*Field == In64 && Value + 8 <= std::min(Body + Length, End))
						{
							*Field = ReadU64(Bytes, Value);
							Value += 8;
						}
					}
				}
				Extra = Body + Length;
			}
			At = Next;
			if (NameLength == 0 || Name[NameLength - 1] == '/' || bEncrypted || (Method != Stored && Method != Deflated))
			{
				continue;
			}
			Entry.bDeflated = Method == Deflated;
			Entry.Name = static_cast<uint32>(Archive->Names.size());
			Entry.NameLength = static_cast<uint16>(NameLength);
			Archive->Names.append(Name, NameLength);
			Archive->Entries.push_back(Entry);
		}
		// Archives made on Windows by older tools divide their folders the other way.
		std::replace(Archive->Names.begin(), Archive->Names.end(), '\\', '/');
		Archive->Index();
		return std::shared_ptr<const FZipArchive>(Archive);
	}

	void FZipArchive::Index()
	{
		std::size_t Size = 16;
		while (Size < Entries.size() * 2)
		{
			Size *= 2;
		}
		Slots.assign(Size, 0);
		for (std::size_t Entry = 0; Entry < Entries.size(); ++Entry)
		{
			std::size_t Slot = std::hash<std::string_view>()(Name(Entry)) & (Size - 1);
			while (Slots[Slot] != 0)
			{
				Slot = (Slot + 1) & (Size - 1);
			}
			Slots[Slot] = static_cast<uint32>(Entry + 1);
		}
	}

	std::optional<std::size_t> FZipArchive::Find(std::string_view Sought) const
	{
		for (std::size_t Slot = std::hash<std::string_view>()(Sought) & (Slots.size() - 1); Slots[Slot] != 0; Slot = (Slot + 1) & (Slots.size() - 1))
		{
			if (Name(Slots[Slot] - 1) == Sought)
			{
				return Slots[Slot] - 1;
			}
		}
		return std::nullopt;
	}

	std::optional<std::vector<uint8>> FZipArchive::Read(std::size_t Number, uint64 MostBytes) const
	{
		const FEntry& Entry = Entries[Number];
		std::vector<uint8> Header(LocalHeaderBytes);
		const uint64 Whole = Source->Size();
		if (Entry.Size > MostBytes || Entry.PackedSize > Whole || Entry.Header > Whole || !Source->Read(Entry.Header, Header) || ReadU32(Header, 0) != LocalHeader)
		{
			return std::nullopt;
		}
		const uint64 From = Entry.Header + LocalHeaderBytes + ReadU16(Header, 26) + ReadU16(Header, 28);
		std::vector<uint8> Bytes(static_cast<std::size_t>(Entry.PackedSize));
		if (!Source->Read(From, Bytes))
		{
			return std::nullopt;
		}
		if (Entry.bDeflated)
		{
			std::vector<uint8> Unpacked(static_cast<std::size_t>(Entry.Size));
			if (!Chd::FInflater().Inflate(Bytes, Unpacked))
			{
				return std::nullopt;
			}
			Bytes = std::move(Unpacked);
		}
		if (Bytes.size() != Entry.Size || Crc32(Bytes) != Entry.Crc)
		{
			return std::nullopt;
		}
		return Bytes;
	}
}
