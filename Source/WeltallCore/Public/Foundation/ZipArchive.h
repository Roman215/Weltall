#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/**
	 * A zip file read in place: its list of files kept, each file's bytes read when asked for, stored or deflated. Files of
	 * more than 4 GB and of more than 65,535 entries (zip64) are read; encrypted entries and split archives are not. Safe to
	 * read from several threads where its source is.
	 */
	class FZipArchive
	{
	public:
		/** Reads the list of files. Folders are left out of it, and so are entries packed in a way that is not read. */
		WELTALLCORE_API static TResult<std::shared_ptr<const FZipArchive>> Open(std::shared_ptr<const IByteSource> Source);

		std::size_t Num() const { return Entries.size(); }
		/** An entry's path within the archive, its folders divided by '/'. */
		std::string_view Name(std::size_t Entry) const { return std::string_view(Names).substr(Entries[Entry].Name, Entries[Entry].NameLength); }
		uint64 Size(std::size_t Entry) const { return Entries[Entry].Size; }
		/** The entry of this very path, in the archive's own case. */
		WELTALLCORE_API std::optional<std::size_t> Find(std::string_view Name) const;
		/** An entry's bytes, none when they cannot be read, are damaged (their CRC-32 differs) or are more than MostBytes. */
		WELTALLCORE_API std::optional<std::vector<uint8>> Read(std::size_t Entry, uint64 MostBytes) const;

	private:
		struct FEntry
		{
			/** Where its header lies in the source. */
			uint64 Header = 0;
			uint64 PackedSize = 0;
			uint64 Size = 0;
			uint32 Crc = 0;
			uint32 Name = 0;
			uint16 NameLength = 0;
			bool bDeflated = false;
		};

		void Index();

		std::shared_ptr<const IByteSource> Source;
		std::vector<FEntry> Entries;
		/** Every entry's name, one after another. */
		std::string Names;
		/** Entries plus one by the hash of their names, 0 where none is; a power of two of them, tried one after another. */
		std::vector<uint32> Slots;
	};
}
