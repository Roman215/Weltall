#include "Foundation/FileByteSource.h"

#include "Foundation/PathText.h"

#include <system_error>

namespace Weltall
{
	namespace
	{
		bool Seek(std::FILE* File, uint64 Offset)
		{
#if defined(_WIN32)
			return _fseeki64(File, static_cast<long long>(Offset), SEEK_SET) == 0;
#else
			return fseeko(File, static_cast<off_t>(Offset), SEEK_SET) == 0;
#endif
		}

		/** Null where it cannot be opened. */
		std::FILE* OpenToRead(const std::filesystem::path& Path)
		{
#if defined(_WIN32)
			std::FILE* File = nullptr;
			return _wfopen_s(&File, Path.c_str(), L"rb") == 0 ? File : nullptr;
#else
			return std::fopen(Path.c_str(), "rb");
#endif
		}
	}

	TResult<std::unique_ptr<FFileByteSource>> FFileByteSource::Open(const std::filesystem::path& Path)
	{
		std::error_code SizeError;
		const auto FileSize = std::filesystem::file_size(Path, SizeError);
		if (SizeError)
		{
			return MakeError("cannot read the size of " + PathText(Path) + ": " + SizeError.message());
		}
		std::FILE* const File = OpenToRead(Path);
		if (File == nullptr)
		{
			return MakeError("cannot open " + PathText(Path));
		}
		return std::unique_ptr<FFileByteSource>(new FFileByteSource(Path, File, FileSize));
	}

	FFileByteSource::~FFileByteSource()
	{
		for (std::FILE* const File : Idle)
		{
			std::fclose(File);
		}
	}

	std::FILE* FFileByteSource::Take() const
	{
		const auto TakeIdle = [this]()
		{
			std::FILE* const File = Idle.back();
			Idle.pop_back();
			return File;
		};
		{
			const std::lock_guard<std::mutex> Lock(Guard);
			if (!Idle.empty())
			{
				return TakeIdle();
			}
		}
		if (std::FILE* const Another = OpenToRead(Path))
		{
			return Another;
		}
		// The system opens no more files: one of the others comes back.
		std::unique_lock<std::mutex> Lock(Guard);
		Returned.wait(Lock, [this]() { return !Idle.empty(); });
		return TakeIdle();
	}

	void FFileByteSource::GiveBack(std::FILE* File) const
	{
		{
			const std::lock_guard<std::mutex> Lock(Guard);
			Idle.push_back(File);
		}
		Returned.notify_one();
	}

	bool FFileByteSource::Read(uint64 Offset, std::span<uint8> Destination) const
	{
		if (Offset > FileSize || Destination.size() > FileSize - Offset)
		{
			return false;
		}
		std::FILE* const File = Take();
		const bool bRead = Seek(File, Offset) && std::fread(Destination.data(), 1, Destination.size(), File) == Destination.size();
		GiveBack(File);
		return bRead;
	}
}
