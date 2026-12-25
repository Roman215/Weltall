#pragma once

#include "Foundation/Types.h"

#include <span>
#include <string>

namespace Weltall
{
	/** The MD5 (RFC 1321) of Bytes in hexadecimal digits: by it outside services know a disc, nothing is kept safe by it. */
	WELTALLCORE_API std::string Md5Hex(std::span<const uint8> Bytes);
}
