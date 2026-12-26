#include "Graphics/Bc7.h"

#include "Chd/ChdInflate.h"
#include "Foundation/LittleEndian.h"
#include "Graphics/TextureRegion.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace Weltall
{
	namespace
	{
		constexpr int32 PixelsInBlock = 16;

		/** What a block's mode keeps in its 128 bits. */
		struct FMode
		{
			uint8 Subsets;
			uint8 PartitionBits;
			uint8 RotationBits;
			uint8 IndexSelectionBits;
			uint8 ColorBits;
			uint8 AlphaBits;
			/** One low bit to each endpoint, or one the two endpoints of a subset share. */
			bool bEndpointLowBits;
			bool bSharedLowBits;
			uint8 IndexBits;
			uint8 SecondIndexBits;
		};

		constexpr std::array<FMode, 8> Modes{{
			{3, 4, 0, 0, 4, 0, true, false, 3, 0},
			{2, 6, 0, 0, 6, 0, false, true, 3, 0},
			{3, 6, 0, 0, 5, 0, false, false, 2, 0},
			{2, 6, 0, 0, 7, 0, true, false, 2, 0},
			{1, 0, 2, 1, 5, 6, false, false, 2, 3},
			{1, 0, 2, 0, 7, 8, false, false, 2, 2},
			{1, 0, 0, 0, 7, 7, true, false, 4, 0},
			{2, 6, 0, 0, 5, 5, true, false, 2, 0},
		}};

		/** The subset of each pixel in the partitions of two, a bit a pixel. */
		constexpr std::array<uint16, 64> Partitions2{
			0xCCCC, 0x8888, 0xEEEE, 0xECC8, 0xC880, 0xFEEC, 0xFEC8, 0xEC80, 0xC800, 0xFFEC, 0xFE80, 0xE800, 0xFFE8, 0xFF00, 0xFFF0, 0xF000,
			0xF710, 0x008E, 0x7100, 0x08CE, 0x008C, 0x7310, 0x3100, 0x8CCE, 0x088C, 0x3110, 0x6666, 0x366C, 0x17E8, 0x0FF0, 0x718E, 0x399C,
			0xAAAA, 0xF0F0, 0x5A5A, 0x33CC, 0x3C3C, 0x55AA, 0x9696, 0xA55A, 0x73CE, 0x13C8, 0x324C, 0x3BDC, 0x6996, 0xC33C, 0x9966, 0x0660,
			0x0272, 0x04E4, 0x4E40, 0x2720, 0xC936, 0x936C, 0x39C6, 0x639C, 0x9336, 0x9CC6, 0x817E, 0xE718, 0xCCF0, 0x0FCC, 0x7744, 0xEE22};

		/** The same of three, two bits a pixel. */
		constexpr std::array<uint32, 64> Partitions3{
			0xAA685050, 0x6A5A5040, 0x5A5A4200, 0x5450A0A8, 0xA5A50000, 0xA0A05050, 0x5555A0A0, 0x5A5A5050,
			0xAA550000, 0xAA555500, 0xAAAA5500, 0x90909090, 0x94949494, 0xA4A4A4A4, 0xA9A59450, 0x2A0A4250,
			0xA5945040, 0x0A425054, 0xA5A5A500, 0x55A0A0A0, 0xA8A85454, 0x6A6A4040, 0xA4A45000, 0x1A1A0500,
			0x0050A4A4, 0xAAA59090, 0x14696914, 0x69691400, 0xA08585A0, 0xAA821414, 0x50A4A450, 0x6A5A0200,
			0xA9A58000, 0x5090A0A8, 0xA8A09050, 0x24242424, 0x00AA5500, 0x24924924, 0x24499224, 0x50A50A50,
			0x500AA550, 0xAAAA4444, 0x66660000, 0xA5A0A5A0, 0x50A050A0, 0x69286928, 0x44AAAA44, 0x66666600,
			0xAA444444, 0x54A854A8, 0x95809580, 0x96969600, 0xA85454A8, 0x80959580, 0xAA141414, 0x96960000,
			0xAAAA1414, 0xA05050A0, 0xA0A5A5A0, 0x96000000, 0x40804080, 0xA9A8A9A8, 0xAAAAAA44, 0x2A4A5254};

		/** The pixel of the second subset of two, and of the second and third of three, whose index is kept a bit short; the first subset's is pixel 0. */
		constexpr std::array<uint8, 64> Anchors2{
			15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2, 8, 2, 2, 8, 8, 15, 2, 8, 2, 2, 8, 8, 2, 2,
			15, 15, 6, 8, 2, 8, 15, 15, 2, 8, 2, 2, 2, 15, 15, 6, 6, 2, 6, 8, 15, 15, 2, 2, 15, 15, 15, 15, 15, 2, 2, 15};
		constexpr std::array<uint8, 64> Anchors3Second{
			3, 3, 15, 15, 8, 3, 15, 15, 8, 8, 6, 6, 6, 5, 3, 3, 3, 3, 8, 15, 3, 3, 6, 10, 5, 8, 8, 6, 8, 5, 15, 15,
			8, 15, 3, 5, 6, 10, 8, 15, 15, 3, 15, 5, 15, 15, 15, 15, 3, 15, 5, 5, 5, 8, 5, 10, 5, 10, 8, 13, 15, 12, 3, 3};
		constexpr std::array<uint8, 64> Anchors3Third{
			15, 8, 8, 3, 15, 15, 3, 8, 15, 15, 15, 15, 15, 15, 15, 8, 15, 8, 15, 3, 15, 8, 15, 8, 3, 15, 6, 10, 15, 15, 10, 8,
			15, 3, 15, 10, 10, 8, 9, 10, 6, 15, 8, 15, 3, 6, 6, 8, 15, 3, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 3, 15, 15, 8};

		/** How far, in 64ths, each index lies from the first endpoint to the second, for indices of 2, 3 and 4 bits. */
		constexpr std::array<uint8, 4> Weights2{0, 21, 43, 64};
		constexpr std::array<uint8, 8> Weights3{0, 9, 18, 27, 37, 46, 55, 64};
		constexpr std::array<uint8, 16> Weights4{0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

		uint32 WeightOf(uint32 Index, uint32 Bits)
		{
			return Bits == 2 ? Weights2[Index] : Bits == 3 ? Weights3[Index] : Weights4[Index];
		}

		/** The block's bits from the lowest on. */
		class FBlockBits
		{
		public:
			explicit FBlockBits(std::span<const uint8, Bc7BlockBytes> Block)
			{
				for (std::size_t Byte = 0; Byte < 8; ++Byte)
				{
					Low |= static_cast<uint64>(Block[Byte]) << (8 * Byte);
					High |= static_cast<uint64>(Block[Byte + 8]) << (8 * Byte);
				}
			}

			uint32 Read(uint32 Count)
			{
				if (Count == 0)
				{
					return 0;
				}
				const uint32 Value = static_cast<uint32>(Low & ((uint64{1} << Count) - 1));
				Low = Low >> Count | High << (64 - Count);
				High >>= Count;
				return Value;
			}

		private:
			uint64 Low = 0;
			uint64 High = 0;
		};

		/** A value of Bits bits widened to 8 by repeating its high bits below it. */
		uint8 Widen(uint32 Value, uint32 Bits)
		{
			const uint32 Shifted = Value << (8 - Bits);
			return static_cast<uint8>(Shifted | Shifted >> Bits);
		}

		uint8 Between(uint32 First, uint32 Second, uint32 Weight)
		{
			return static_cast<uint8>((First * (64 - Weight) + Second * Weight + 32) >> 6);
		}

		constexpr std::size_t HeaderBytes = 32;
		constexpr uint32 PackedFlag = 1;
		/** The two bytes a zlib stream begins with, before its Deflate blocks. */
		constexpr std::size_t ZlibHeaderBytes = 2;
		constexpr uint8 SemiTransparentFrom = 128;
	}

	void DecodeBc7Block(std::span<const uint8, Bc7BlockBytes> Block, std::span<uint8, 64> Pixels)
	{
		uint32 Number = 0;
		while (Number < Modes.size() && (Block[0] >> Number & 1) == 0)
		{
			++Number;
		}
		if (Number == Modes.size())
		{
			std::fill(Pixels.begin(), Pixels.end(), uint8{0});
			return;
		}
		const FMode& Mode = Modes[Number];
		FBlockBits Bits(Block);
		Bits.Read(Number + 1);
		const uint32 Partition = Bits.Read(Mode.PartitionBits);
		const uint32 Rotation = Bits.Read(Mode.RotationBits);
		const uint32 IndexSelection = Bits.Read(Mode.IndexSelectionBits);

		// Every endpoint's red, then their green, blue and alpha, then the low bits they end in.
		const uint32 Endpoints = Mode.Subsets * 2u;
		std::array<std::array<uint32, 4>, 6> Kept{};
		for (uint32 Channel = 0; Channel < 4; ++Channel)
		{
			for (uint32 Endpoint = 0; Endpoint < Endpoints; ++Endpoint)
			{
				Kept[Endpoint][Channel] = Bits.Read(Channel < 3 ? Mode.ColorBits : Mode.AlphaBits);
			}
		}
		std::array<std::array<uint8, 4>, 6> Ends{};
		const bool bLowBits = Mode.bEndpointLowBits || Mode.bSharedLowBits;
		uint32 LowBit = 0;
		for (uint32 Endpoint = 0; Endpoint < Endpoints; ++Endpoint)
		{
			if (Mode.bEndpointLowBits || (Mode.bSharedLowBits && Endpoint % 2 == 0))
			{
				LowBit = Bits.Read(1);
			}
			for (uint32 Channel = 0; Channel < 4; ++Channel)
			{
				const uint32 ChannelBits = Channel < 3 ? Mode.ColorBits : Mode.AlphaBits;
				const uint32 Value = bLowBits ? Kept[Endpoint][Channel] << 1 | LowBit : Kept[Endpoint][Channel];
				Ends[Endpoint][Channel] = ChannelBits == 0 ? 255 : Widen(Value, ChannelBits + (bLowBits ? 1u : 0u));
			}
		}

		std::array<uint8, PixelsInBlock> Subset{};
		std::array<bool, PixelsInBlock> bAnchor{};
		bAnchor[0] = true;
		if (Mode.Subsets == 2)
		{
			bAnchor[Anchors2[Partition]] = true;
		}
		else if (Mode.Subsets == 3)
		{
			bAnchor[Anchors3Second[Partition]] = true;
			bAnchor[Anchors3Third[Partition]] = true;
		}
		std::array<uint32, PixelsInBlock> First{};
		std::array<uint32, PixelsInBlock> Second{};
		for (uint32 Pixel = 0; Pixel < PixelsInBlock; ++Pixel)
		{
			Subset[Pixel] = static_cast<uint8>(Mode.Subsets == 2 ? Partitions2[Partition] >> Pixel & 1 : Mode.Subsets == 3 ? Partitions3[Partition] >> (2 * Pixel) & 3 : 0);
			First[Pixel] = Bits.Read(Mode.IndexBits - (bAnchor[Pixel] ? 1u : 0u));
		}
		for (uint32 Pixel = 0; Mode.SecondIndexBits != 0 && Pixel < PixelsInBlock; ++Pixel)
		{
			Second[Pixel] = Bits.Read(Mode.SecondIndexBits - (Pixel == 0 ? 1u : 0u));
		}

		for (uint32 Pixel = 0; Pixel < PixelsInBlock; ++Pixel)
		{
			uint32 ColorWeight = WeightOf(First[Pixel], Mode.IndexBits);
			uint32 AlphaWeight = Mode.SecondIndexBits != 0 ? WeightOf(Second[Pixel], Mode.SecondIndexBits) : ColorWeight;
			if (IndexSelection != 0)
			{
				std::swap(ColorWeight, AlphaWeight);
			}
			const std::array<uint8, 4>& From = Ends[Subset[Pixel] * 2u];
			const std::array<uint8, 4>& To = Ends[Subset[Pixel] * 2u + 1];
			uint8* Out = &Pixels[Pixel * 4];
			for (std::size_t Channel = 0; Channel < 3; ++Channel)
			{
				Out[Channel] = Between(From[Channel], To[Channel], ColorWeight);
			}
			Out[3] = Between(From[3], To[3], AlphaWeight);
			if (Rotation != 0)
			{
				std::swap(Out[3], Out[Rotation - 1]);
			}
		}
	}

	FImageRgba8 DecodeBc7(std::span<const uint8> Blocks, int32 Width, int32 Height)
	{
		FImageRgba8 Image{Width, Height, std::vector<uint8>(static_cast<std::size_t>(Width) * static_cast<std::size_t>(Height) * 4)};
		std::array<uint8, 64> Pixels{};
		std::size_t At = 0;
		for (int32 Top = 0; Top < Height; Top += 4)
		{
			const int32 Rows = std::min(4, Height - Top);
			for (int32 Left = 0; Left < Width; Left += 4, At += Bc7BlockBytes)
			{
				DecodeBc7Block(Blocks.subspan(At).first<Bc7BlockBytes>(), Pixels);
				const std::size_t Bytes = static_cast<std::size_t>(std::min(4, Width - Left)) * 4;
				for (int32 Row = 0; Row < Rows; ++Row)
				{
					const std::size_t Into = (static_cast<std::size_t>(Top + Row) * static_cast<std::size_t>(Width) + static_cast<std::size_t>(Left)) * 4;
					std::memcpy(&Image.Pixels[Into], &Pixels[static_cast<std::size_t>(Row) * 16], Bytes);
				}
			}
		}
		return Image;
	}

	FImageRgba8 DecodeBc7Halved(std::span<const uint8> Blocks, int32 Width, int32 Height)
	{
		const int32 Across = (Width + 1) / 2;
		const int32 Down = (Height + 1) / 2;
		FImageRgba8 Image{Across, Down, std::vector<uint8>(static_cast<std::size_t>(Across) * static_cast<std::size_t>(Down) * 4)};
		std::array<uint8, 64> Pixels{};
		std::size_t At = 0;
		for (int32 Top = 0; Top < Height; Top += 4)
		{
			for (int32 Left = 0; Left < Width; Left += 4, At += Bc7BlockBytes)
			{
				DecodeBc7Block(Blocks.subspan(At).first<Bc7BlockBytes>(), Pixels);
				for (int32 Y = Top; Y < std::min(Top + 4, Height); Y += 2)
				{
					for (int32 X = Left; X < std::min(Left + 4, Width); X += 2)
					{
						// The picture's last column and row may stand alone.
						const std::size_t First = static_cast<std::size_t>((Y - Top) * 4 + X - Left) * 4;
						const std::size_t Right = X + 1 < Width ? 4 : 0;
						const std::size_t Below = Y + 1 < Height ? 16 : 0;
						uint8* const Out = &Image.Pixels[(static_cast<std::size_t>(Y / 2) * static_cast<std::size_t>(Across) + static_cast<std::size_t>(X / 2)) * 4];
						for (std::size_t Channel = First; Channel < First + 4; ++Channel)
						{
							Out[Channel - First] = static_cast<uint8>((Pixels[Channel] + Pixels[Channel + Right] + Pixels[Channel + Below] + Pixels[Channel + Right + Below] + 2) / 4);
						}
					}
				}
			}
		}
		return Image;
	}

	bool IsBc7File(std::span<const uint8> File)
	{
		return File.size() >= HeaderBytes && std::memcmp(File.data(), "XBC7", 4) == 0;
	}

	TResult<FBc7Picture> ReadBc7Blocks(std::span<const uint8> File, int64 MostPixels)
	{
		using LittleEndian::ReadU32;
		if (!IsBc7File(File))
		{
			return MakeError("not a picture of this kind");
		}
		const uint32 Width = ReadU32(File, 8);
		const uint32 Height = ReadU32(File, 12);
		const uint32 Bytes = ReadU32(File, 24);
		// VRAM's 1024 units, four texels each, eight times as fine.
		constexpr uint32 MostAcross = 32768;
		if (Width == 0 || Height == 0 || Width > MostAcross || Height > MostAcross || static_cast<int64>(Width) * Height > MostPixels)
		{
			return MakeError("a picture of " + std::to_string(Width) + " x " + std::to_string(Height) + " pixels is not read");
		}
		const std::size_t Needed = Bc7Bytes(static_cast<int32>(Width), static_cast<int32>(Height));
		const std::span<const uint8> Blocks = File.subspan(HeaderBytes);
		FBc7Picture Picture{static_cast<int32>(Width), static_cast<int32>(Height), {}};
		if ((ReadU32(File, 28) & PackedFlag) != 0)
		{
			// Every smaller size is a quarter of the one before, and the smallest ones a whole block each.
			if (Bytes < Needed || Bytes > Needed * 2 + 16 * Bc7BlockBytes || Blocks.size() < ZlibHeaderBytes)
			{
				return MakeError("its header does not fit its picture");
			}
			Picture.Blocks.resize(Bytes);
			if (!Chd::FInflater().Inflate(Blocks.subspan(ZlibHeaderBytes), Picture.Blocks))
			{
				return MakeError("its blocks cannot be unpacked");
			}
			Picture.Blocks.resize(Needed);
			return Picture;
		}
		if (Blocks.size() < Needed)
		{
			return MakeError("it is cut short");
		}
		Picture.Blocks.assign(Blocks.begin(), Blocks.begin() + static_cast<std::ptrdiff_t>(Needed));
		return Picture;
	}

	TResult<FImageRgba8> ReadBc7Picture(std::span<const uint8> File, int64 MostPixels)
	{
		const TResult<FBc7Picture> Read = ReadBc7Blocks(File, MostPixels);
		if (!Read)
		{
			return Read.Error();
		}
		FImageRgba8 Image = DecodeBc7(Read->Blocks, Read->Width, Read->Height);
		for (std::size_t At = 0; At < Image.Pixels.size(); At += 4)
		{
			uint8* Pixel = &Image.Pixels[At];
			const bool bHole = (Pixel[0] | Pixel[1] | Pixel[2] | Pixel[3]) == 0;
			Pixel[3] = bHole ? TexelKindAlpha::Transparent : Pixel[3] >= SemiTransparentFrom ? TexelKindAlpha::SemiTransparent : TexelKindAlpha::Plain;
		}
		return Image;
	}
}
