#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/Texture.h"

#include <span>
#include <vector>

namespace Weltall
{
	inline constexpr std::size_t Bc7BlockBytes = 16;

	/** A BC7 block's 4 x 4 pixels as RGBA, row by row; a block of no mode is all zeros, as the format has it. */
	WELTALLCORE_API void DecodeBc7Block(std::span<const uint8, Bc7BlockBytes> Block, std::span<uint8, 64> Pixels);

	/** The bytes the blocks of a picture this large take. */
	constexpr std::size_t Bc7Bytes(int32 Width, int32 Height)
	{
		return (static_cast<std::size_t>(Width) + 3) / 4 * ((static_cast<std::size_t>(Height) + 3) / 4) * Bc7BlockBytes;
	}

	/** The picture its blocks hold, row by row of blocks; Blocks must hold them all (Bc7Bytes). */
	WELTALLCORE_API FImageRgba8 DecodeBc7(std::span<const uint8> Blocks, int32 Width, int32 Height);
	/** The same at half its size each way (rounded up), each pixel the mean of those it stands for. */
	WELTALLCORE_API FImageRgba8 DecodeBc7Halved(std::span<const uint8> Blocks, int32 Width, int32 Height);

	/** A picture as its blocks, Bc7Bytes(Width, Height) of them. */
	struct FBc7Picture
	{
		int32 Width = 0;
		int32 Height = 0;
		std::vector<uint8> Blocks;
	};

	/** Whether File begins as Xenogears HD's own pictures do (ReadBc7Picture). */
	WELTALLCORE_API bool IsBc7File(std::span<const uint8> File);

	/**
	 * A picture of an HD pack in the form Xenogears HD keeps its own in (".bc7"): a header of 32 bytes ("XBC7", its version,
	 * the picture's size, how many sizes it comes in, the kinds of alpha in it, their bytes in all and whether zlib packed
	 * them), then its blocks, the largest size first. Its pixels are as Beetle PSX HW keeps a pack's: all zero for a hole,
	 * alpha 0 beside any colour for one drawn opaque, above one half for one with the console's bit 15. They are given with
	 * their kinds in alpha (TexelKindAlpha). A picture of more than MostPixels is refused.
	 */
	WELTALLCORE_API TResult<FImageRgba8> ReadBc7Picture(std::span<const uint8> File, int64 MostPixels);
	/** The same file's picture as its blocks, for a GPU that reads them. */
	WELTALLCORE_API TResult<FBc7Picture> ReadBc7Blocks(std::span<const uint8> File, int64 MostPixels);
}
