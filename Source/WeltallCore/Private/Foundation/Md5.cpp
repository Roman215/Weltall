#include "Foundation/Md5.h"

#include <algorithm>
#include <array>
#include <bit>

namespace Weltall
{
	namespace
	{
		constexpr std::size_t BlockSize = 64;

		constexpr std::array<uint32, 64> Sines{
			0xD76AA478, 0xE8C7B756, 0x242070DB, 0xC1BDCEEE, 0xF57C0FAF, 0x4787C62A, 0xA8304613, 0xFD469501,
			0x698098D8, 0x8B44F7AF, 0xFFFF5BB1, 0x895CD7BE, 0x6B901122, 0xFD987193, 0xA679438E, 0x49B40821,
			0xF61E2562, 0xC040B340, 0x265E5A51, 0xE9B6C7AA, 0xD62F105D, 0x02441453, 0xD8A1E681, 0xE7D3FBC8,
			0x21E1CDE6, 0xC33707D6, 0xF4D50D87, 0x455A14ED, 0xA9E3E905, 0xFCEFA3F8, 0x676F02D9, 0x8D2A4C8A,
			0xFFFA3942, 0x8771F681, 0x6D9D6122, 0xFDE5380C, 0xA4BEEA44, 0x4BDECFA9, 0xF6BB4B60, 0xBEBFBC70,
			0x289B7EC6, 0xEAA127FA, 0xD4EF3085, 0x04881D05, 0xD9D4D039, 0xE6DB99E5, 0x1FA27CF8, 0xC4AC5665,
			0xF4292244, 0x432AFF97, 0xAB9423A7, 0xFC93A039, 0x655B59C3, 0x8F0CCC92, 0xFFEFF47D, 0x85845DD1,
			0x6FA87E4F, 0xFE2CE6E0, 0xA3014314, 0x4E0811A1, 0xF7537E82, 0xBD3AF235, 0x2AD7D2BB, 0xEB86D391,
		};
		constexpr std::array<std::array<int, 4>, 4> Turns{{{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}}};

		void AddBlock(std::array<uint32, 4>& State, const uint8* Block)
		{
			std::array<uint32, 16> Words{};
			for (std::size_t Byte = 0; Byte < BlockSize; ++Byte)
			{
				Words[Byte / 4] |= uint32{Block[Byte]} << (8 * (Byte % 4));
			}
			auto [A, B, C, D] = State;
			for (std::size_t Step = 0; Step < BlockSize; ++Step)
			{
				uint32 Mixed = 0;
				std::size_t Word = Step;
				switch (Step / 16)
				{
				case 0:
					Mixed = (B & C) | (~B & D);
					break;
				case 1:
					Mixed = (D & B) | (~D & C);
					Word = (5 * Step + 1) % 16;
					break;
				case 2:
					Mixed = B ^ C ^ D;
					Word = (3 * Step + 5) % 16;
					break;
				default:
					Mixed = C ^ (B | ~D);
					Word = 7 * Step % 16;
					break;
				}
				const uint32 Turned = std::rotl(A + Mixed + Sines[Step] + Words[Word], Turns[Step / 16][Step % 4]);
				A = D;
				D = C;
				C = B;
				B += Turned;
			}
			State[0] += A;
			State[1] += B;
			State[2] += C;
			State[3] += D;
		}
	}

	std::string Md5Hex(std::span<const uint8> Bytes)
	{
		std::array<uint32, 4> State{0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476};
		const std::size_t Whole = Bytes.size() / BlockSize * BlockSize;
		for (std::size_t Offset = 0; Offset < Whole; Offset += BlockSize)
		{
			AddBlock(State, Bytes.data() + Offset);
		}
		// The rest, the mark of the end and the length in bits: one block, or two where the length has no room in the first.
		std::array<uint8, 2 * BlockSize> Last{};
		const std::span<const uint8> Rest = Bytes.subspan(Whole);
		std::copy(Rest.begin(), Rest.end(), Last.begin());
		Last[Rest.size()] = 0x80;
		const std::size_t LastSize = Rest.size() + 1 + 8 <= BlockSize ? BlockSize : 2 * BlockSize;
		const uint64 Bits = uint64{Bytes.size()} * 8;
		for (std::size_t Byte = 0; Byte < 8; ++Byte)
		{
			Last[LastSize - 8 + Byte] = static_cast<uint8>(Bits >> (8 * Byte));
		}
		for (std::size_t Offset = 0; Offset < LastSize; Offset += BlockSize)
		{
			AddBlock(State, Last.data() + Offset);
		}
		constexpr char Digits[] = "0123456789abcdef";
		std::string Hex;
		for (const uint32 Word : State)
		{
			for (int32 Byte = 0; Byte < 4; ++Byte)
			{
				const uint8 Value = static_cast<uint8>(Word >> (8 * Byte));
				Hex.push_back(Digits[Value >> 4]);
				Hex.push_back(Digits[Value & 0x0F]);
			}
		}
		return Hex;
	}
}
