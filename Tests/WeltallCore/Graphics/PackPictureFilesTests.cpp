#include "Foundation/Crc32.h"
#include "Graphics/Bc7.h"
#include "Graphics/TextureRegion.h"
#include "Graphics/WebpLossless.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <functional>
#include <initializer_list>
#include <string_view>
#include <vector>

using namespace Weltall;

namespace
{
	constexpr int64 AnySize = 1 << 24;

	std::vector<uint8> FromHex(std::string_view Text)
	{
		const auto Digit = [](char Character) { return static_cast<uint8>(Character <= '9' ? Character - '0' : Character - 'a' + 10); };
		std::vector<uint8> Bytes;
		for (std::size_t At = 0; At + 1 < Text.size(); At += 2)
		{
			Bytes.push_back(static_cast<uint8>(Digit(Text[At]) << 4 | Digit(Text[At + 1])));
		}
		return Bytes;
	}

	using FPixel = std::array<uint32, 4>;

	struct FWebpCase
	{
		const char* What;
		std::string_view Hex;
		int32 Width;
		int32 Height;
		std::function<FPixel(uint32, uint32)> At;
	};

	void Put32(std::vector<uint8>& Bytes, uint32 Value)
	{
		for (int32 Shift = 0; Shift < 32; Shift += 8)
		{
			Bytes.push_back(static_cast<uint8>(Value >> Shift));
		}
	}

	/** An HD pack's picture of the blocks, not packed. */
	std::vector<uint8> PackPicture(uint32 Width, uint32 Height, const std::vector<uint8>& Blocks)
	{
		std::vector<uint8> File{'X', 'B', 'C', '7'};
		for (const uint32 Value : {1u, Width, Height, 1u, 0u, static_cast<uint32>(Blocks.size()), 0u})
		{
			Put32(File, Value);
		}
		File.insert(File.end(), Blocks.begin(), Blocks.end());
		return File;
	}
}

TEST_CASE("Lossless WebP pictures are read pixel for pixel, whichever way they were packed", "[Graphics]")
{
	// Made with libwebp's strongest lossless setting from the formulas beside them.
	const std::vector<FWebpCase> Cases{
		{"colours and alphas all over",
			"524946467c000000574542505650384c700000002f06000110cd1148dae26d7f44ffe3bbfa47a1fb1f30c83612c19dc8fbabfc0bf49d10b46d9b9e573cdaa787a06ddb507100"
			"bde03f426a22498ac6cb1d64c8c1057270818d7140f67989f988f5d8aacdd8a8b7636d7707907f8080bcfdaa54404012f72e08482815e2ee3e24fe082001",
			7, 5,
			[](uint32 X, uint32 Y)
			{
				const uint32 V = (X * 7919 + Y * 104729 + 12345) * 2654435761u;
				return FPixel{V >> 24, V >> 16 & 255, V >> 8 & 255, (V & 1) != 0 ? 255 : V >> 1 & 255};
			}},
		{"a few colours, several to a stored pixel",
			"524946463e000000574542505650384c320000002f2000041035a069db48740ed3f107f3d7e9c7faa0b277b3efbfdab66d188d6ec91d236d37de1f0870553602e06a06f8e91a", 33, 17,
			[](uint32 X, uint32 Y)
			{
				const std::array<FPixel, 3> Colors{{{200, 40, 30, 255}, {0, 0, 0, 0}, {12, 90, 200, 255}}};
				return Colors[(X / 3 + Y / 2) % 3];
			}},
		{"a smooth slope of colours",
			"5249464646000000574542505650384c390000002f27c0050001816cb2e76f9e4044ff33e72e22fa1f50dcb611d2a3fdf766782948db8045d9110ba6b86b2cc504c0f2bc1a86"
			"611425cfebdf0300",
			40, 24, [](uint32 X, uint32 Y) { return FPixel{X * 4 & 255, (X * 3 + Y * 5) & 255, (Y * 6 + 40) & 255, 255}; }},
		{"colours that repeat, with holes",
			"5249464698000000574542505650384c8b0000002f24000710b93244f43f7611d1ff80a2b68d24c3287faeb347b5fb1f08b38c2427a77d8437d8f2115e4050e4ff688adcb66d"
			"3a4eb2bafb0984050cd260406103826c10b0f66bc10080ee7341a543a9478e57c40284797319a803c2f00e889c1b7d13853a91d24d472e8c3e083a11d401d1050361460904cf"
			"bc1840510d0371fff7b7ee8d3fffd6bd81010000",
			37, 29,
			[](uint32 X, uint32 Y) { return FPixel{X / 2 * 16 & 255, Y / 2 * 24 & 255, (X / 4 + Y / 4) * 40 & 255, (X + Y) % 5 != 0 ? 255u : 0u}; }},
	};
	for (const FWebpCase& Case : Cases)
	{
		INFO(Case.What);
		const std::vector<uint8> File = FromHex(Case.Hex);
		CHECK(IsWebp(File));
		const auto Image = ReadLosslessWebp(File, AnySize);
		REQUIRE(Image);
		REQUIRE((Image->Width == Case.Width && Image->Height == Case.Height));
		int32 Wrong = 0;
		for (int32 Y = 0; Y < Case.Height; ++Y)
		{
			for (int32 X = 0; X < Case.Width; ++X)
			{
				const FPixel Expected = Case.At(static_cast<uint32>(X), static_cast<uint32>(Y));
				for (std::size_t Channel = 0; Channel < 4; ++Channel)
				{
					Wrong += Image->Pixels[static_cast<std::size_t>(Y * Case.Width + X) * 4 + Channel] != Expected[Channel] ? 1 : 0;
				}
			}
		}
		CHECK(Wrong == 0);
		CHECK_FALSE(ReadLosslessWebp(File, Case.Width * Case.Height - 1));
		// Cut short or changed anywhere, it is refused or read as another picture, never past its bytes.
		for (std::size_t Size = 0; Size < File.size(); ++Size)
		{
			CHECK_FALSE((Size < 26 && ReadLosslessWebp(std::span(File).first(Size), AnySize)));
			std::vector<uint8> Changed = File;
			Changed[Size] ^= 0x5A;
			static_cast<void>(ReadLosslessWebp(Changed, AnySize));
		}
	}
	CHECK_FALSE(IsWebp(FromHex("89504e470d0a1a0a0000000d")));
}

TEST_CASE("BC7 blocks of every mode give the pixels the format says", "[Graphics]")
{
	// A block of each mode and its 16 pixels' CRC-32, as another decoder of the format gives them; the last has no mode.
	const std::array<std::pair<std::string_view, uint32>, 9> Blocks{{
		{"a7d966eb31651fc162c1347a546705f3", 0x4A5ADD3A},
		{"ce676920c1dc0e1ef67cffd9046c54e4", 0x9C153D6E},
		{"dcdea7d0875f2a246cd9fd01d2951a0e", 0x411A2967},
		{"88a10e8dde3920d546441c8f37f694e6", 0x03BC8FCE},
		{"f0536f3e771cd541e4ca112ebdaac8b7", 0xC0DD6960},
		{"20a7b652b08178c1f1e27baff3d39f98", 0x7778E072},
		{"40cbd0a83cfcbe65fed1b6caebbcfb4e", 0xB131B2D3},
		{"80b4901e88fc08d5c90d24064f48d34d", 0xE0367A2A},
		{"0081b9f8a47ac9fe810f4c41730660fe", 0x758D6336},
	}};
	std::vector<uint8> Together;
	for (const auto& [Hex, Crc] : Blocks)
	{
		INFO(Hex);
		const std::vector<uint8> Block = FromHex(Hex);
		std::array<uint8, 64> Pixels{};
		DecodeBc7Block(std::span(Block).first<Bc7BlockBytes>(), Pixels);
		CHECK(Crc32(Pixels) == Crc);
		Together.insert(Together.end(), Block.begin(), Block.end());
	}
	// Laid beside each other in a picture whose last column and row of blocks are cut to its size.
	const FImageRgba8 Image = DecodeBc7(Together, 11, 10);
	REQUIRE(Image.Pixels.size() == 11 * 10 * 4);
	std::array<uint8, 64> Fifth{};
	DecodeBc7Block(std::span(Together).subspan(5 * Bc7BlockBytes).first<Bc7BlockBytes>(), Fifth);
	CHECK(std::equal(&Image.Pixels[(5 * 11 + 8) * 4], &Image.Pixels[(5 * 11 + 11) * 4], &Fifth[16]));

	// Halved, a pixel is the mean of the four under it, and at the last column of the picture's two.
	const FImageRgba8 Halved = DecodeBc7Halved(Together, 11, 10);
	REQUIRE((Halved.Width == 6 && Halved.Height == 5));
	const auto MeanOf = [&Image](std::initializer_list<int32> Places, int32 Channel)
	{
		int32 Sum = static_cast<int32>(Places.size()) / 2;
		for (const int32 Place : Places)
		{
			Sum += Image.Pixels[static_cast<std::size_t>(Place * 4 + Channel)];
		}
		return static_cast<uint8>(Sum / static_cast<int32>(Places.size()));
	};
	for (int32 Channel = 0; Channel < 4; ++Channel)
	{
		CHECK(Halved.Pixels[static_cast<std::size_t>((3 * 6 + 2) * 4 + Channel)] == MeanOf({6 * 11 + 4, 6 * 11 + 5, 7 * 11 + 4, 7 * 11 + 5}, Channel));
		CHECK(Halved.Pixels[static_cast<std::size_t>((1 * 6 + 5) * 4 + Channel)] == MeanOf({2 * 11 + 10, 3 * 11 + 10}, Channel));
	}
}

TEST_CASE("An HD pack's own pictures give each pixel its kind", "[Graphics]")
{
	// Mode 5, one endpoint pair: every pixel its first endpoint. Colours of 7 bits, alpha of 8.
	const auto Flat = [](uint32 Color, uint32 Alpha)
	{
		// The mode's six bits, two of rotation, red's two endpoints, green's, blue's, then alpha's; every index 0.
		uint64 Low = 1u << 5;
		int32 At = 8;
		for (const uint32 Channel : {Color, Color, Color})
		{
			Low |= static_cast<uint64>(Channel) << At | static_cast<uint64>(Channel) << (At + 7);
			At += 14;
		}
		Low |= static_cast<uint64>(Alpha) << At | static_cast<uint64>(Alpha) << (At + 8);
		std::vector<uint8> Block(Bc7BlockBytes, 0);
		for (std::size_t Byte = 0; Byte < 8; ++Byte)
		{
			Block[Byte] = static_cast<uint8>(Low >> (8 * Byte));
		}
		// Alpha's second endpoint runs on into the block's second half.
		Block[8] = static_cast<uint8>(Alpha >> 6);
		return Block;
	};
	std::vector<uint8> Blocks;
	for (const auto& [Color, Alpha] : {std::pair<uint32, uint32>{0, 0}, {64, 0}, {64, 255}})
	{
		const std::vector<uint8> Block = Flat(Color, Alpha);
		Blocks.insert(Blocks.end(), Block.begin(), Block.end());
	}
	const std::vector<uint8> File = PackPicture(12, 4, Blocks);
	const auto Image = ReadBc7Picture(File, AnySize);
	REQUIRE(Image);
	CHECK(Image->Pixels[3] == TexelKindAlpha::Transparent);
	CHECK((Image->Pixels[4 * 4] == 129 && Image->Pixels[4 * 4 + 3] == TexelKindAlpha::Plain));
	CHECK((Image->Pixels[8 * 4] == 129 && Image->Pixels[8 * 4 + 3] == TexelKindAlpha::SemiTransparent));
	CHECK_FALSE(ReadBc7Picture(File, 47));
	CHECK_FALSE(ReadBc7Picture(std::span(File).first(File.size() - 1), AnySize));
	CHECK_FALSE(ReadBc7Picture(PackPicture(0, 4, Blocks), AnySize));
	CHECK_FALSE(ReadBc7Picture(std::span(File).subspan(1), AnySize));

	// The same blocks in a zlib stream of one stored part.
	std::vector<uint8> Packed = PackPicture(12, 4, {});
	Packed[24] = static_cast<uint8>(Blocks.size());
	Packed[28] = 1;
	Packed.insert(Packed.end(), {0x78, 0x01, 0x01, static_cast<uint8>(Blocks.size()), 0, static_cast<uint8>(~Blocks.size()), 0xFF});
	Packed.insert(Packed.end(), Blocks.begin(), Blocks.end());
	const auto Unpacked = ReadBc7Picture(Packed, AnySize);
	REQUIRE(Unpacked);
	CHECK(Unpacked->Pixels == Image->Pixels);
}
