#include "Graphics/WebpLossless.h"

#include "Chd/ChdBitReader.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <vector>

namespace Weltall
{
	namespace
	{
		using FBits = Chd::FLsbBitReader;

		constexpr uint32 LiteralCodes = 256;
		constexpr uint32 LengthCodes = 24;
		constexpr uint32 DistanceCodes = 40;
		constexpr uint32 LongestCode = 15;
		constexpr uint32 MostCacheBits = 11;
		constexpr uint32 Black = 0xFF000000;

		uint32 DivideRoundingUp(uint32 Size, uint32 Bits)
		{
			return (Size + (1u << Bits) - 1) >> Bits;
		}

		/** A canonical prefix code of up to 15 bits, its short codes found in a table and the longer ones a bit at a time. */
		class FPrefixCode
		{
		public:
			/** False when the lengths are no whole code. A code of one symbol takes no bits. */
			bool Build(std::span<const uint8> Lengths)
			{
				Counts.fill(0);
				uint32 Used = 0;
				uint32 Last = 0;
				for (uint32 Symbol = 0; Symbol < Lengths.size(); ++Symbol)
				{
					if (Lengths[Symbol] != 0)
					{
						++Counts[Lengths[Symbol]];
						++Used;
						Last = Symbol;
					}
				}
				Only.reset();
				if (Used <= 1)
				{
					Only = static_cast<uint16>(Last);
					return true;
				}
				int32 Left = 1;
				for (uint32 Length = 1; Length <= LongestCode; ++Length)
				{
					Left = Left * 2 - Counts[Length];
					if (Left < 0)
					{
						return false;
					}
				}
				if (Left != 0)
				{
					return false;
				}
				std::array<uint32, LongestCode + 2> Offsets{};
				for (uint32 Length = 1; Length <= LongestCode; ++Length)
				{
					Offsets[Length + 1] = Offsets[Length] + Counts[Length];
				}
				Symbols.resize(Used);
				for (uint32 Symbol = 0; Symbol < Lengths.size(); ++Symbol)
				{
					if (Lengths[Symbol] != 0)
					{
						Symbols[Offsets[Lengths[Symbol]]++] = static_cast<uint16>(Symbol);
					}
				}
				Fast.fill({});
				uint32 Code = 0;
				uint32 Index = 0;
				for (uint32 Length = 1; Length <= FastBits; ++Length, Code <<= 1)
				{
					for (uint32 Each = 0; Each < Counts[Length]; ++Each, ++Code, ++Index)
					{
						uint32 Reversed = 0;
						for (uint32 Bit = 0; Bit < Length; ++Bit)
						{
							Reversed = Reversed << 1 | (Code >> Bit & 1);
						}
						for (uint32 Slot = Reversed; Slot < Fast.size(); Slot += 1u << Length)
						{
							Fast[Slot] = {Symbols[Index], static_cast<uint8>(Length)};
						}
					}
				}
				return true;
			}

			uint32 Decode(FBits& Bits) const
			{
				if (Only)
				{
					return *Only;
				}
				const uint32 Ahead = Bits.Peek(LongestCode);
				const FEntry& Entry = Fast[Ahead & (Fast.size() - 1)];
				if (Entry.Length != 0)
				{
					Bits.Skip(Entry.Length);
					return Entry.Symbol;
				}
				uint32 Code = 0;
				uint32 First = 0;
				uint32 Index = 0;
				for (uint32 Length = 1; Length <= LongestCode; ++Length)
				{
					Code |= Ahead >> (Length - 1) & 1;
					if (Code - First < Counts[Length])
					{
						Bits.Skip(Length);
						return Symbols[Index + Code - First];
					}
					Index += Counts[Length];
					First = (First + Counts[Length]) << 1;
					Code <<= 1;
				}
				// A whole code has a symbol for every fifteen bits.
				return 0;
			}

		private:
			static constexpr uint32 FastBits = 9;

			struct FEntry
			{
				uint16 Symbol = 0;
				uint8 Length = 0;
			};

			std::array<FEntry, 1u << FastBits> Fast{};
			std::array<uint16, LongestCode + 1> Counts{};
			std::vector<uint16> Symbols;
			std::optional<uint16> Only;
		};

		/** The codes the pixels of one group of blocks are written in. */
		struct FCodeGroup
		{
			/** Green, a copy's length or an entry of the colour cache. */
			FPrefixCode Green;
			FPrefixCode Red;
			FPrefixCode Blue;
			FPrefixCode Alpha;
			FPrefixCode Distance;
		};

		bool ReadCode(FBits& Bits, uint32 SymbolCount, FPrefixCode& Code)
		{
			std::vector<uint8> Lengths(SymbolCount, 0);
			if (Bits.Read(1) != 0)
			{
				// One or two symbols written out, a bit each when there are two.
				const uint32 Count = Bits.Read(1) + 1;
				const uint32 First = Bits.Read(Bits.Read(1) != 0 ? 8 : 1);
				const uint32 Second = Count == 2 ? Bits.Read(8) : First;
				if (First >= SymbolCount || Second >= SymbolCount)
				{
					return false;
				}
				Lengths[First] = 1;
				Lengths[Second] = 1;
				return Code.Build(Lengths);
			}
			constexpr std::array<uint8, 19> Order{17, 18, 0, 1, 2, 3, 4, 5, 16, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
			std::array<uint8, Order.size()> LengthLengths{};
			for (uint32 Index = 0, Count = Bits.Read(4) + 4; Index < Count; ++Index)
			{
				LengthLengths[Order[Index]] = static_cast<uint8>(Bits.Read(3));
			}
			FPrefixCode LengthCode;
			if (!LengthCode.Build(LengthLengths))
			{
				return false;
			}
			uint32 Tokens = SymbolCount;
			if (Bits.Read(1) != 0)
			{
				Tokens = 2 + Bits.Read(2 + 2 * Bits.Read(3));
				if (Tokens > SymbolCount)
				{
					return false;
				}
			}
			uint8 Previous = 8;
			for (uint32 Symbol = 0; Symbol < SymbolCount && Tokens > 0; --Tokens)
			{
				const uint32 Length = LengthCode.Decode(Bits);
				if (Length < 16)
				{
					Lengths[Symbol++] = static_cast<uint8>(Length);
					Previous = Length != 0 ? static_cast<uint8>(Length) : Previous;
					continue;
				}
				const uint32 Repeats = Length == 16 ? 3 + Bits.Read(2) : Length == 17 ? 3 + Bits.Read(3) : 11 + Bits.Read(7);
				if (Repeats > SymbolCount - Symbol)
				{
					return false;
				}
				std::fill_n(Lengths.begin() + Symbol, Repeats, Length == 16 ? Previous : uint8{0});
				Symbol += Repeats;
			}
			return !Bits.Overran() && Code.Build(Lengths);
		}

		bool ReadGroup(FBits& Bits, uint32 CacheSize, FCodeGroup& Group)
		{
			return ReadCode(Bits, LiteralCodes + LengthCodes + CacheSize, Group.Green) && ReadCode(Bits, LiteralCodes, Group.Red) &&
				ReadCode(Bits, LiteralCodes, Group.Blue) && ReadCode(Bits, LiteralCodes, Group.Alpha) && ReadCode(Bits, DistanceCodes, Group.Distance);
		}

		/** A copy's length or distance from its code: the first four themselves, the others with the bits that follow. */
		uint32 ReadCopyValue(FBits& Bits, uint32 Code)
		{
			if (Code < 4)
			{
				return Code + 1;
			}
			const uint32 Extra = (Code - 2) >> 1;
			return ((2 + (Code & 1)) << Extra) + Bits.Read(Extra) + 1;
		}

		/** The pixels near the one being written that the first 120 distances name: how many columns before it, and how many rows above. */
		constexpr std::array<std::array<int8, 2>, 120> NearPixels{{
			{0, 1}, {1, 0}, {1, 1}, {-1, 1}, {0, 2}, {2, 0}, {1, 2}, {-1, 2}, {2, 1}, {-2, 1}, {2, 2}, {-2, 2}, {0, 3}, {3, 0}, {1, 3}, {-1, 3},
			{3, 1}, {-3, 1}, {2, 3}, {-2, 3}, {3, 2}, {-3, 2}, {0, 4}, {4, 0}, {1, 4}, {-1, 4}, {4, 1}, {-4, 1}, {3, 3}, {-3, 3}, {2, 4}, {-2, 4},
			{4, 2}, {-4, 2}, {0, 5}, {3, 4}, {-3, 4}, {4, 3}, {-4, 3}, {5, 0}, {1, 5}, {-1, 5}, {5, 1}, {-5, 1}, {2, 5}, {-2, 5}, {5, 2}, {-5, 2},
			{4, 4}, {-4, 4}, {3, 5}, {-3, 5}, {5, 3}, {-5, 3}, {0, 6}, {6, 0}, {1, 6}, {-1, 6}, {6, 1}, {-6, 1}, {2, 6}, {-2, 6}, {6, 2}, {-6, 2},
			{4, 5}, {-4, 5}, {5, 4}, {-5, 4}, {3, 6}, {-3, 6}, {6, 3}, {-6, 3}, {0, 7}, {7, 0}, {1, 7}, {-1, 7}, {5, 5}, {-5, 5}, {7, 1}, {-7, 1},
			{4, 6}, {-4, 6}, {6, 4}, {-6, 4}, {2, 7}, {-2, 7}, {7, 2}, {-7, 2}, {3, 7}, {-3, 7}, {7, 3}, {-7, 3}, {5, 6}, {-5, 6}, {6, 5}, {-6, 5},
			{8, 0}, {4, 7}, {-4, 7}, {7, 4}, {-7, 4}, {8, 1}, {8, 2}, {6, 6}, {-6, 6}, {8, 3}, {5, 7}, {-5, 7}, {7, 5}, {-7, 5}, {8, 4}, {6, 7},
			{-6, 7}, {7, 6}, {-7, 6}, {8, 5}, {7, 7}, {-7, 7}, {8, 6}, {8, 7}}};

		std::size_t DistanceOf(uint32 Value, uint32 Width)
		{
			if (Value > NearPixels.size())
			{
				return Value - NearPixels.size();
			}
			const std::array<int8, 2>& Near = NearPixels[Value - 1];
			const int64 Distance = Near[0] + static_cast<int64>(Near[1]) * Width;
			return static_cast<std::size_t>(std::max<int64>(Distance, 1));
		}

		/** Pixels as the stream keeps them: alpha in the top byte, then red, green and blue. */
		using FPixels = std::vector<uint32>;

		/** An image as the stream writes one: the picture itself (bMain, whose blocks may choose among groups of codes) or what a transform keeps. */
		bool ReadImage(FBits& Bits, uint32 Width, uint32 Height, bool bMain, FPixels& Pixels)
		{
			const std::size_t Count = static_cast<std::size_t>(Width) * Height;
			const uint32 CacheBits = Bits.Read(1) != 0 ? Bits.Read(4) : 0;
			if (CacheBits > MostCacheBits || Bits.Overran())
			{
				return false;
			}
			const uint32 CacheSize = CacheBits != 0 ? 1u << CacheBits : 0;
			FPixels Blocks;
			uint32 BlockBits = 0;
			uint32 BlocksWide = 0;
			std::size_t GroupCount = 1;
			if (bMain && Bits.Read(1) != 0)
			{
				BlockBits = Bits.Read(3) + 2;
				BlocksWide = DivideRoundingUp(Width, BlockBits);
				if (!ReadImage(Bits, BlocksWide, DivideRoundingUp(Height, BlockBits), false, Blocks))
				{
					return false;
				}
				for (uint32& Block : Blocks)
				{
					Block = Block >> 8 & 0xFFFF;
					GroupCount = std::max<std::size_t>(GroupCount, Block + 1);
				}
			}
			// One at a time, so that a damaged count ends with the file's bytes.
			std::vector<FCodeGroup> Groups;
			while (Groups.size() < GroupCount)
			{
				if (!ReadGroup(Bits, CacheSize, Groups.emplace_back()))
				{
					return false;
				}
			}
			std::vector<uint32> Cache(CacheSize, 0);
			const auto Remember = [&Cache, CacheBits](uint32 Pixel)
			{
				if (CacheBits != 0)
				{
					Cache[(0x1E35A7BDu * Pixel) >> (32 - CacheBits)] = Pixel;
				}
			};
			Pixels.assign(Count, 0);
			for (std::size_t At = 0; At < Count;)
			{
				if (Bits.Overran())
				{
					return false;
				}
				const FCodeGroup& Group = Blocks.empty() ? Groups.front()
					: Groups[Blocks[(At / Width >> BlockBits) * BlocksWide + (At % Width >> BlockBits)]];
				const uint32 Symbol = Group.Green.Decode(Bits);
				if (Symbol < LiteralCodes)
				{
					const uint32 Red = Group.Red.Decode(Bits);
					const uint32 Blue = Group.Blue.Decode(Bits);
					const uint32 Alpha = Group.Alpha.Decode(Bits);
					Pixels[At] = Alpha << 24 | Red << 16 | Symbol << 8 | Blue;
					Remember(Pixels[At++]);
				}
				else if (Symbol < LiteralCodes + LengthCodes)
				{
					const std::size_t Length = ReadCopyValue(Bits, Symbol - LiteralCodes);
					const std::size_t Distance = DistanceOf(ReadCopyValue(Bits, Group.Distance.Decode(Bits)), Width);
					if (Distance > At || Length > Count - At)
					{
						return false;
					}
					for (const std::size_t End = At + Length; At < End; ++At)
					{
						Pixels[At] = Pixels[At - Distance];
						Remember(Pixels[At]);
					}
				}
				else
				{
					Pixels[At] = Cache[Symbol - LiteralCodes - LengthCodes];
					Remember(Pixels[At++]);
				}
			}
			return !Bits.Overran();
		}

		uint32 ChannelOf(uint32 Pixel, uint32 Shift)
		{
			return Pixel >> Shift & 0xFF;
		}

		/** The sum of two pixels, each channel on its own. */
		uint32 AddPixels(uint32 A, uint32 B)
		{
			const uint32 AlphaGreen = (A & 0xFF00FF00) + (B & 0xFF00FF00);
			const uint32 RedBlue = (A & 0x00FF00FF) + (B & 0x00FF00FF);
			return (AlphaGreen & 0xFF00FF00) | (RedBlue & 0x00FF00FF);
		}

		uint32 AveragePixels(uint32 A, uint32 B)
		{
			return (((A ^ B) & 0xFEFEFEFE) >> 1) + (A & B);
		}

		/** Each channel made by Of from its values in the pixels, within a byte. */
		template <typename TOf>
		uint32 ByChannel(TOf&& Of)
		{
			uint32 Pixel = 0;
			for (uint32 Shift = 0; Shift < 32; Shift += 8)
			{
				Pixel |= static_cast<uint32>(std::clamp(Of(Shift), 0, 255)) << Shift;
			}
			return Pixel;
		}

		/** Left or Top, whichever is nearer to Left + Top - TopLeft over all channels. */
		uint32 SelectPixel(uint32 Left, uint32 Top, uint32 TopLeft)
		{
			int32 FromLeft = 0;
			int32 FromTop = 0;
			for (uint32 Shift = 0; Shift < 32; Shift += 8)
			{
				const int32 Corner = static_cast<int32>(ChannelOf(TopLeft, Shift));
				FromLeft += std::abs(static_cast<int32>(ChannelOf(Top, Shift)) - Corner);
				FromTop += std::abs(static_cast<int32>(ChannelOf(Left, Shift)) - Corner);
			}
			return FromLeft < FromTop ? Left : Top;
		}

		uint32 Predict(uint32 Mode, uint32 Left, uint32 Top, uint32 TopLeft, uint32 TopRight)
		{
			switch (Mode)
			{
			case 1:
				return Left;
			case 2:
				return Top;
			case 3:
				return TopRight;
			case 4:
				return TopLeft;
			case 5:
				return AveragePixels(AveragePixels(Left, TopRight), Top);
			case 6:
				return AveragePixels(Left, TopLeft);
			case 7:
				return AveragePixels(Left, Top);
			case 8:
				return AveragePixels(TopLeft, Top);
			case 9:
				return AveragePixels(Top, TopRight);
			case 10:
				return AveragePixels(AveragePixels(Left, TopLeft), AveragePixels(Top, TopRight));
			case 11:
				return SelectPixel(Left, Top, TopLeft);
			case 12:
				return ByChannel([Left, Top, TopLeft](uint32 Shift)
				{
					return static_cast<int32>(ChannelOf(Left, Shift) + ChannelOf(Top, Shift)) - static_cast<int32>(ChannelOf(TopLeft, Shift));
				});
			case 13:
				return ByChannel([Middle = AveragePixels(Left, Top), TopLeft](uint32 Shift)
				{
					const int32 Value = static_cast<int32>(ChannelOf(Middle, Shift));
					return Value + (Value - static_cast<int32>(ChannelOf(TopLeft, Shift))) / 2;
				});
			default:
				return Black;
			}
		}

		enum class ETransform : uint8
		{
			Predictor,
			Color,
			SubtractGreen,
			ColorIndexing,
		};

		/** A step the encoder took, undone after the pixels are read, the last first. */
		struct FTransform
		{
			ETransform Kind = ETransform::Predictor;
			uint32 Bits = 0;
			/** The width the step gives back. */
			uint32 Width = 0;
			FPixels Data;
		};

		void UndoPredictor(const FTransform& Transform, uint32 Height, FPixels& Pixels)
		{
			const uint32 Width = Transform.Width;
			const uint32 BlocksWide = DivideRoundingUp(Width, Transform.Bits);
			for (uint32 Y = 0; Y < Height; ++Y)
			{
				uint32* Row = &Pixels[static_cast<std::size_t>(Y) * Width];
				const uint32* Above = Y == 0 ? nullptr : Row - Width;
				for (uint32 X = 0; X < Width; ++X)
				{
					uint32 Predicted = Black;
					if (Y == 0)
					{
						Predicted = X == 0 ? Black : Row[X - 1];
					}
					else if (X == 0)
					{
						Predicted = Above[0];
					}
					else
					{
						const uint32 Mode = Transform.Data[static_cast<std::size_t>(Y >> Transform.Bits) * BlocksWide + (X >> Transform.Bits)] >> 8 & 0xF;
						// Past the last column the one above to the right is this row's first pixel, the next in memory.
						Predicted = Predict(Mode, Row[X - 1], Above[X], Above[X - 1], Above[X + 1]);
					}
					Row[X] = AddPixels(Row[X], Predicted);
				}
			}
		}

		uint32 ColorShift(uint32 Factor, uint32 Channel)
		{
			return static_cast<uint32>((static_cast<int32>(static_cast<int8>(Factor)) * static_cast<int8>(Channel)) >> 5);
		}

		void UndoColor(const FTransform& Transform, uint32 Height, FPixels& Pixels)
		{
			const uint32 Width = Transform.Width;
			const uint32 BlocksWide = DivideRoundingUp(Width, Transform.Bits);
			for (uint32 Y = 0; Y < Height; ++Y)
			{
				for (uint32 X = 0; X < Width; ++X)
				{
					const uint32 Factors = Transform.Data[static_cast<std::size_t>(Y >> Transform.Bits) * BlocksWide + (X >> Transform.Bits)];
					uint32& Pixel = Pixels[static_cast<std::size_t>(Y) * Width + X];
					const uint32 Green = ChannelOf(Pixel, 8);
					const uint32 Red = (ChannelOf(Pixel, 16) + ColorShift(ChannelOf(Factors, 0), Green)) & 0xFF;
					const uint32 Blue = (ChannelOf(Pixel, 0) + ColorShift(ChannelOf(Factors, 8), Green) + ColorShift(ChannelOf(Factors, 16), Red)) & 0xFF;
					Pixel = (Pixel & 0xFF00FF00) | Red << 16 | Blue;
				}
			}
		}

		void UndoSubtractGreen(FPixels& Pixels)
		{
			for (uint32& Pixel : Pixels)
			{
				const uint32 Green = ChannelOf(Pixel, 8);
				Pixel = AddPixels(Pixel, Green << 16 | Green);
			}
		}

		/** The pixels' colours from their numbers in the table, several to a pixel where the table is small. */
		void UndoColorIndexing(const FTransform& Transform, uint32 Height, FPixels& Pixels)
		{
			const uint32 Width = Transform.Width;
			const uint32 PackedWidth = DivideRoundingUp(Width, Transform.Bits);
			const uint32 IndexBits = 8u >> Transform.Bits;
			const uint32 Within = (1u << Transform.Bits) - 1;
			FPixels Colored(static_cast<std::size_t>(Width) * Height);
			for (uint32 Y = 0; Y < Height; ++Y)
			{
				for (uint32 X = 0; X < Width; ++X)
				{
					const uint32 Packed = ChannelOf(Pixels[static_cast<std::size_t>(Y) * PackedWidth + (X >> Transform.Bits)], 8);
					const uint32 Index = Packed >> ((X & Within) * IndexBits) & ((1u << IndexBits) - 1);
					Colored[static_cast<std::size_t>(Y) * Width + X] = Index < Transform.Data.size() ? Transform.Data[Index] : 0;
				}
			}
			Pixels = std::move(Colored);
		}

		/** Reads a transform's own data; Width becomes that of the pixels the stream goes on with. */
		bool ReadTransform(FBits& Bits, uint32& Width, uint32 Height, FTransform& Transform)
		{
			Transform.Kind = static_cast<ETransform>(Bits.Read(2));
			Transform.Width = Width;
			switch (Transform.Kind)
			{
			case ETransform::Predictor:
			case ETransform::Color:
				Transform.Bits = Bits.Read(3) + 2;
				return ReadImage(Bits, DivideRoundingUp(Width, Transform.Bits), DivideRoundingUp(Height, Transform.Bits), false, Transform.Data);
			case ETransform::ColorIndexing:
			{
				const uint32 Colors = Bits.Read(8) + 1;
				if (!ReadImage(Bits, Colors, 1, false, Transform.Data))
				{
					return false;
				}
				for (std::size_t Color = 1; Color < Transform.Data.size(); ++Color)
				{
					Transform.Data[Color] = AddPixels(Transform.Data[Color], Transform.Data[Color - 1]);
				}
				Transform.Bits = Colors <= 2 ? 3 : Colors <= 4 ? 2 : Colors <= 16 ? 1 : 0;
				Width = DivideRoundingUp(Width, Transform.Bits);
				return true;
			}
			case ETransform::SubtractGreen:
				break;
			}
			return true;
		}

		/** The VP8L chunk of a WebP file, empty without one. */
		std::span<const uint8> LosslessChunk(std::span<const uint8> File)
		{
			for (std::size_t At = 12; At + 8 <= File.size();)
			{
				const std::size_t Size = LittleEndian::ReadU32(File, At + 4);
				if (std::memcmp(&File[At], "VP8L", 4) == 0)
				{
					return File.subspan(At + 8, std::min(Size, File.size() - At - 8));
				}
				At += 8 + Size + (Size & 1);
			}
			return {};
		}
	}

	bool IsWebp(std::span<const uint8> File)
	{
		return File.size() >= 12 && std::memcmp(File.data(), "RIFF", 4) == 0 && std::memcmp(File.data() + 8, "WEBP", 4) == 0;
	}

	TResult<FImageRgba8> ReadLosslessWebp(std::span<const uint8> File, int64 MostPixels)
	{
		constexpr uint8 Signature = 0x2F;
		if (!IsWebp(File))
		{
			return MakeError("not a WebP picture");
		}
		const std::span<const uint8> Chunk = LosslessChunk(File);
		if (Chunk.size() < 5 || Chunk[0] != Signature)
		{
			return MakeError("a WebP picture that is not lossless");
		}
		FBits Bits(Chunk.subspan(1));
		const uint32 Width = Bits.Read(14) + 1;
		const uint32 Height = Bits.Read(14) + 1;
		const bool bAlpha = Bits.Read(1) != 0;
		if (Bits.Read(3) != 0)
		{
			return MakeError("a WebP picture of a later kind");
		}
		if (static_cast<int64>(Width) * Height > MostPixels)
		{
			return MakeError("a picture of " + std::to_string(Width) + " x " + std::to_string(Height) + " pixels is not read");
		}
		std::vector<FTransform> Transforms;
		uint32 StoredWidth = Width;
		uint32 Taken = 0;
		while (Bits.Read(1) != 0)
		{
			FTransform& Transform = Transforms.emplace_back();
			const uint32 Kind = Bits.Peek(2);
			if ((Taken >> Kind & 1) != 0 || !ReadTransform(Bits, StoredWidth, Height, Transform))
			{
				return MakeError("a damaged WebP picture");
			}
			Taken |= 1u << Kind;
		}
		FPixels Pixels;
		if (!ReadImage(Bits, StoredWidth, Height, true, Pixels))
		{
			return MakeError("a damaged WebP picture");
		}
		for (auto Transform = Transforms.rbegin(); Transform != Transforms.rend(); ++Transform)
		{
			switch (Transform->Kind)
			{
			case ETransform::Predictor:
				UndoPredictor(*Transform, Height, Pixels);
				break;
			case ETransform::Color:
				UndoColor(*Transform, Height, Pixels);
				break;
			case ETransform::SubtractGreen:
				UndoSubtractGreen(Pixels);
				break;
			case ETransform::ColorIndexing:
				UndoColorIndexing(*Transform, Height, Pixels);
				break;
			}
		}
		FImageRgba8 Image{static_cast<int32>(Width), static_cast<int32>(Height), std::vector<uint8>(Pixels.size() * 4)};
		uint8* Out = Image.Pixels.data();
		for (const uint32 Pixel : Pixels)
		{
			*Out++ = static_cast<uint8>(Pixel >> 16);
			*Out++ = static_cast<uint8>(Pixel >> 8);
			*Out++ = static_cast<uint8>(Pixel);
			*Out++ = bAlpha ? static_cast<uint8>(Pixel >> 24) : uint8{255};
		}
		return Image;
	}
}
