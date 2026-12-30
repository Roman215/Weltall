#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"

#include <condition_variable>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <vector>

namespace Weltall
{
	/** A file read through the C standard library, from several threads at once: none waits while another reads much. */
	class FFileByteSource final : public IByteSource
	{
	public:
		WELTALLCORE_API static TResult<std::unique_ptr<FFileByteSource>> Open(const std::filesystem::path& Path);

		WELTALLCORE_API ~FFileByteSource() override;
		FFileByteSource(const FFileByteSource&) = delete;
		FFileByteSource& operator=(const FFileByteSource&) = delete;

		uint64 Size() const override { return FileSize; }
		WELTALLCORE_API bool Read(uint64 Offset, std::span<uint8> Destination) const override;

	private:
		FFileByteSource(std::filesystem::path InPath, std::FILE* First, uint64 InSize) : Path(std::move(InPath)), FileSize(InSize), Idle{First} {}

		/** The file open for one read alone, which seeks in it first: opened once more where every other is being read. */
		std::FILE* Take() const;
		void GiveBack(std::FILE* File) const;

		std::filesystem::path Path;
		uint64 FileSize;
		mutable std::mutex Guard;
		mutable std::condition_variable Returned;
		mutable std::vector<std::FILE*> Idle;
	};
}
