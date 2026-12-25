#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"

#include <memory>

#if !defined(_WIN32)
namespace Weltall
{
	/** An open file known by its descriptor alone (what Android gives for a file another app keeps), read from several threads at once. */
	class FDescriptorByteSource final : public IByteSource
	{
	public:
		/** Takes the descriptor, closed with the source or here on an error: one whose bytes come in order only (a pipe) is refused. */
		WELTALLCORE_API static TResult<std::unique_ptr<FDescriptorByteSource>> Take(int Descriptor);

		WELTALLCORE_API ~FDescriptorByteSource() override;
		FDescriptorByteSource(const FDescriptorByteSource&) = delete;
		FDescriptorByteSource& operator=(const FDescriptorByteSource&) = delete;

		uint64 Size() const override { return FileSize; }
		WELTALLCORE_API bool Read(uint64 Offset, std::span<uint8> Destination) const override;

	private:
		FDescriptorByteSource(int InDescriptor, uint64 InSize) : Descriptor(InDescriptor), FileSize(InSize) {}

		int Descriptor;
		uint64 FileSize;
	};
}
#endif
