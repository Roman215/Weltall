#pragma once

#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Weltall
{
	/** Bytes packed as a raw Deflate stream (RFC 1951), about as small as zlib's usual level makes them; Chd::FInflater unpacks it. */
	WELTALLCORE_API std::vector<uint8> Deflate(std::span<const uint8> Bytes);
}
