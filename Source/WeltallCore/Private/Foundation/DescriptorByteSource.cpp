#include "Foundation/DescriptorByteSource.h"

#if !defined(_WIN32)
#include <algorithm>
#include <cerrno>
#include <string>
#include <sys/types.h>
#include <unistd.h>

namespace Weltall
{
	TResult<std::unique_ptr<FDescriptorByteSource>> FDescriptorByteSource::Take(int Descriptor)
	{
		if (Descriptor < 0)
		{
			return MakeError("the file is not open");
		}
		const off_t End = ::lseek(Descriptor, 0, SEEK_END);
		if (End < 0)
		{
			const int Why = errno;
			::close(Descriptor);
			return MakeError("the file cannot be read out of order (error " + std::to_string(Why) + ")");
		}
		return std::unique_ptr<FDescriptorByteSource>(new FDescriptorByteSource(Descriptor, static_cast<uint64>(End)));
	}

	FDescriptorByteSource::~FDescriptorByteSource()
	{
		::close(Descriptor);
	}

	bool FDescriptorByteSource::Read(uint64 Offset, std::span<uint8> Destination) const
	{
		if (Offset > FileSize || Destination.size() > FileSize - Offset)
		{
			return false;
		}
		constexpr std::size_t MostAtOnce = std::size_t{1} << 30;
		while (!Destination.empty())
		{
			const ssize_t Count = ::pread(Descriptor, Destination.data(), std::min(Destination.size(), MostAtOnce), static_cast<off_t>(Offset));
			if (Count < 0 && errno == EINTR)
			{
				continue;
			}
			if (Count <= 0)
			{
				return false;
			}
			Destination = Destination.subspan(static_cast<std::size_t>(Count));
			Offset += static_cast<uint64>(Count);
		}
		return true;
	}
}
#endif
