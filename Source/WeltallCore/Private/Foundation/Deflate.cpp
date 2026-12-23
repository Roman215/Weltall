#include "Foundation/Deflate.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace Weltall
{
	namespace
	{
		constexpr uint32 LiteralCodes = 286;
		constexpr uint32 DistanceCodes = 30;
		constexpr uint32 LengthCodes = 19;
		constexpr uint32 EndOfBlock = 256;
		constexpr uint32 LongestCode = 15;
		constexpr uint32 LongestLengthCode = 7;
		constexpr std::size_t WindowBytes = 32768;
		constexpr uint32 LeastMatch = 3;
		constexpr uint32 LongestMatch = 258;
		constexpr uint32 HashBits = 15;
		/** The places looked at for a match, a quarter of them where a good one is there already, and the length that is one. */
		constexpr uint32 MostTries = 96;
		constexpr uint32 GoodMatch = 16;
		/** A match this long is taken without looking whether the next byte begins a longer one. */
		constexpr uint32 LongEnough = 64;
		constexpr std::size_t TokensInBlock = 32768;
		constexpr std::size_t MostStored = 65535;

		/** The order a block lists the code lengths' own code lengths in. */
		constexpr std::array<uint8, LengthCodes> CodeLengthOrder{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

		/** A length or a distance as Deflate writes it: its code, and the bits that say which of the code's values it is. */
		struct FCoded
		{
			uint16 Code = 0;
			uint8 ExtraBits = 0;
			uint16 Extra = 0;
		};

		uint32 HighestBit(uint32 Value)
		{
			uint32 Bit = 0;
			while (Value > 1)
			{
				Value >>= 1;
				++Bit;
			}
			return Bit;
		}

		/** Lengths come four codes to each count of extra bits, distances two. */
		FCoded CodeOf(uint32 Value, uint32 CodesPerStepBits)
		{
			if (Value < 2u << CodesPerStepBits)
			{
				return {static_cast<uint16>(Value), 0, 0};
			}
			const uint32 Extra = HighestBit(Value) - CodesPerStepBits;
			return {static_cast<uint16>((Extra << CodesPerStepBits) + (Value >> Extra)), static_cast<uint8>(Extra), static_cast<uint16>(Value & ((1u << Extra) - 1))};
		}

		FCoded LengthCode(uint32 Length)
		{
			FCoded Coded = Length == LongestMatch ? FCoded{28, 0, 0} : CodeOf(Length - LeastMatch, 2);
			Coded.Code = static_cast<uint16>(Coded.Code + EndOfBlock + 1);
			return Coded;
		}

		FCoded DistanceCode(uint32 Distance)
		{
			return CodeOf(Distance - 1, 1);
		}

		/** A literal byte (no distance) or a match. */
		struct FToken
		{
			uint16 Value = 0;
			uint16 Distance = 0;
		};

		class FBitWriter
		{
		public:
			void Put(uint32 Value, uint32 Count)
			{
				Buffer |= static_cast<uint64>(Value) << Buffered;
				Buffered += Count;
				while (Buffered >= 8)
				{
					Bytes.push_back(static_cast<uint8>(Buffer));
					Buffer >>= 8;
					Buffered -= 8;
				}
			}

			void ToByte()
			{
				if (Buffered > 0)
				{
					Put(0, 8 - Buffered);
				}
			}

			void Append(std::span<const uint8> More) { Bytes.insert(Bytes.end(), More.begin(), More.end()); }
			std::vector<uint8> Take() { return std::move(Bytes); }

		private:
			std::vector<uint8> Bytes;
			uint64 Buffer = 0;
			uint32 Buffered = 0;
		};

		/** A Huffman code made for how often each symbol comes, none longer than Longest bits. */
		class FCode
		{
		public:
			FCode(std::span<const uint32> Counts, uint32 Longest) : Lengths(Counts.size()), Codes(Counts.size())
			{
				MakeLengths(Counts, Longest);
				MakeCodes();
			}

			void Put(FBitWriter& Writer, uint32 Symbol) const { Writer.Put(Codes[Symbol], Lengths[Symbol]); }
			uint32 LengthOf(uint32 Symbol) const { return Lengths[Symbol]; }

			/** How many symbols from the first a block has to list, at least Least. */
			uint32 Listed(uint32 Least) const
			{
				uint32 Count = static_cast<uint32>(Lengths.size());
				while (Count > Least && Lengths[Count - 1] == 0)
				{
					--Count;
				}
				return Count;
			}

		private:
			void MakeLengths(std::span<const uint32> Counts, uint32 Longest)
			{
				struct FNode
				{
					uint64 Weight = 0;
					uint32 Parent = 0;
				};
				std::vector<uint32> Used;
				for (uint32 Symbol = 0; Symbol < Counts.size(); ++Symbol)
				{
					if (Counts[Symbol] > 0)
					{
						Used.push_back(Symbol);
					}
				}
				if (Used.size() < 2)
				{
					// A code is a bit long at least, and some readers take only a whole one.
					const uint32 Only = Used.empty() ? 0 : Used.front();
					Lengths[Only] = 1;
					Lengths[Only == 0 ? 1 : 0] = 1;
					return;
				}
				std::stable_sort(Used.begin(), Used.end(), [&Counts](uint32 A, uint32 B) { return Counts[A] < Counts[B]; });
				// The two lightest joined again and again: leaves in order, and the joined ones, which come in order by themselves.
				std::vector<FNode> Nodes;
				Nodes.reserve(Used.size() * 2);
				for (const uint32 Symbol : Used)
				{
					Nodes.push_back({Counts[Symbol], 0});
				}
				const std::size_t Leaves = Used.size();
				std::size_t NextLeaf = 0;
				std::size_t NextJoined = Leaves;
				const auto Lightest = [&]()
				{
					const bool bLeaf = NextLeaf < Leaves && (NextJoined == Nodes.size() || Nodes[NextLeaf].Weight <= Nodes[NextJoined].Weight);
					return bLeaf ? NextLeaf++ : NextJoined++;
				};
				for (std::size_t Joined = 1; Joined < Leaves; ++Joined)
				{
					const std::size_t A = Lightest();
					const std::size_t B = Lightest();
					Nodes[A].Parent = Nodes[B].Parent = static_cast<uint32>(Nodes.size());
					Nodes.push_back({Nodes[A].Weight + Nodes[B].Weight, 0});
				}
				std::vector<uint32> Depths(Nodes.size());
				std::array<uint32, 64> OfLength{};
				for (std::size_t Node = Nodes.size() - 1; Node-- > 0;)
				{
					Depths[Node] = Depths[Nodes[Node].Parent] + 1;
					if (Node < Leaves)
					{
						++OfLength[std::min(Depths[Node], Longest)];
					}
				}
				// Codes cut to the longest length are too many: one shorter code made longer makes room for two each time.
				uint32 Room = 0;
				for (uint32 Length = 1; Length <= Longest; ++Length)
				{
					Room += OfLength[Length] << (Longest - Length);
				}
				while (Room > 1u << Longest)
				{
					--OfLength[Longest];
					uint32 Length = Longest - 1;
					while (OfLength[Length] == 0)
					{
						--Length;
					}
					--OfLength[Length];
					OfLength[Length + 1] += 2;
					--Room;
				}
				std::size_t Rarest = 0;
				for (uint32 Length = Longest; Length > 0; --Length)
				{
					for (uint32 Each = 0; Each < OfLength[Length]; ++Each)
					{
						Lengths[Used[Rarest++]] = static_cast<uint8>(Length);
					}
				}
			}

			void MakeCodes()
			{
				std::array<uint32, LongestCode + 2> Next{};
				for (const uint8 Length : Lengths)
				{
					if (Length != 0)
					{
						++Next[Length + 1u];
					}
				}
				for (uint32 Length = 1; Length <= LongestCode; ++Length)
				{
					Next[Length + 1] = (Next[Length] + Next[Length + 1]) << 1;
				}
				for (std::size_t Symbol = 0; Symbol < Lengths.size(); ++Symbol)
				{
					const uint32 Length = Lengths[Symbol];
					if (Length == 0)
					{
						continue;
					}
					// A code goes out from its first bit, where the rest of the stream does from its lowest.
					uint32 Code = Next[Length]++;
					uint32 Turned = 0;
					for (uint32 Bit = 0; Bit < Length; ++Bit, Code >>= 1)
					{
						Turned = Turned << 1 | (Code & 1);
					}
					Codes[Symbol] = static_cast<uint16>(Turned);
				}
			}

			std::vector<uint8> Lengths;
			std::vector<uint16> Codes;
		};

		/** The matches of the bytes behind each place, found through the last place each three bytes began. */
		class FMatcher
		{
		public:
			explicit FMatcher(std::span<const uint8> InBytes) : Bytes(InBytes), Newest(std::size_t{1} << HashBits, None), Older(WindowBytes, None) {}

			void Note(std::size_t At)
			{
				if (At + LeastMatch > Bytes.size())
				{
					return;
				}
				uint32& Last = Newest[HashAt(At)];
				Older[At % WindowBytes] = Last;
				Last = static_cast<uint32>(At);
			}

			/** The longest match before At longer than Beyond, its length 0 where there is none. */
			FToken Find(std::size_t At, uint32 Beyond) const
			{
				FToken Best;
				const uint32 Most = static_cast<uint32>(std::min<std::size_t>(LongestMatch, Bytes.size() - At));
				uint32 Length = std::max(Beyond, LeastMatch - 1);
				if (Most <= Length)
				{
					return Best;
				}
				const uint8* const Here = Bytes.data() + At;
				uint32 Tries = Beyond >= GoodMatch ? MostTries / 4 : MostTries;
				for (uint32 From = Newest[HashAt(At)]; From != None && At - From <= WindowBytes - 1 && Tries > 0; From = Older[From % WindowBytes], --Tries)
				{
					const uint8* const There = Bytes.data() + From;
					if (There[Length] != Here[Length] || There[0] != Here[0])
					{
						continue;
					}
					uint32 Same = 0;
					while (Same < Most && There[Same] == Here[Same])
					{
						++Same;
					}
					if (Same > Length)
					{
						Length = Same;
						Best = {static_cast<uint16>(Same), static_cast<uint16>(At - From)};
						if (Same == Most)
						{
							break;
						}
					}
				}
				return Best;
			}

		private:
			static constexpr uint32 None = 0xFFFFFFFF;

			std::size_t HashAt(std::size_t At) const
			{
				const uint32 Three = static_cast<uint32>(Bytes[At]) | static_cast<uint32>(Bytes[At + 1]) << 8 | static_cast<uint32>(Bytes[At + 2]) << 16;
				return Three * 0x9E3779B1u >> (32 - HashBits);
			}

			std::span<const uint8> Bytes;
			std::vector<uint32> Newest;
			std::vector<uint32> Older;
		};

		void PutStored(FBitWriter& Writer, std::span<const uint8> Bytes, bool bLast)
		{
			do
			{
				const std::span<const uint8> Part = Bytes.first(std::min(Bytes.size(), MostStored));
				Bytes = Bytes.subspan(Part.size());
				Writer.Put(bLast && Bytes.empty() ? 1 : 0, 1);
				Writer.Put(0, 2);
				Writer.ToByte();
				Writer.Put(static_cast<uint32>(Part.size()), 16);
				Writer.Put(static_cast<uint32>(Part.size()) ^ 0xFFFF, 16);
				Writer.Append(Part);
			} while (!Bytes.empty());
		}

		/** The lengths of a block's two codes as a run-length list of its own: symbols of the third code and their extra bits. */
		std::vector<FCoded> ListLengths(std::span<const uint8> Lengths)
		{
			std::vector<FCoded> List;
			for (std::size_t At = 0; At < Lengths.size();)
			{
				std::size_t Run = 1;
				while (At + Run < Lengths.size() && Lengths[At + Run] == Lengths[At])
				{
					++Run;
				}
				const uint8 Length = Lengths[At];
				At += Run;
				if (Length == 0)
				{
					while (Run >= 3)
					{
						const std::size_t Part = std::min<std::size_t>(Run, 138);
						List.push_back(Part < 11 ? FCoded{17, 3, static_cast<uint16>(Part - 3)} : FCoded{18, 7, static_cast<uint16>(Part - 11)});
						Run -= Part;
					}
				}
				else
				{
					List.push_back({Length, 0, 0});
					--Run;
					while (Run >= 3)
					{
						const std::size_t Part = std::min<std::size_t>(Run, 6);
						List.push_back({16, 2, static_cast<uint16>(Part - 3)});
						Run -= Part;
					}
				}
				for (; Run > 0; --Run)
				{
					List.push_back({Length, 0, 0});
				}
			}
			return List;
		}

		/** A block of tokens under codes made for them, or the bytes themselves where those are no more. */
		void PutBlock(FBitWriter& Writer, std::span<const FToken> Tokens, std::span<const uint8> Bytes, bool bLast)
		{
			std::array<uint32, LiteralCodes> LiteralCounts{};
			std::array<uint32, DistanceCodes> DistanceCounts{};
			uint64 ExtraBits = 0;
			for (const FToken& Token : Tokens)
			{
				if (Token.Distance == 0)
				{
					++LiteralCounts[Token.Value];
					continue;
				}
				const FCoded Length = LengthCode(Token.Value);
				const FCoded Distance = DistanceCode(Token.Distance);
				++LiteralCounts[Length.Code];
				++DistanceCounts[Distance.Code];
				ExtraBits += Length.ExtraBits + Distance.ExtraBits;
			}
			++LiteralCounts[EndOfBlock];
			const FCode Literals(LiteralCounts, LongestCode);
			const FCode Distances(DistanceCounts, LongestCode);
			const uint32 LiteralsListed = Literals.Listed(257);
			const uint32 DistancesListed = Distances.Listed(1);
			std::vector<uint8> Lengths;
			for (uint32 Symbol = 0; Symbol < LiteralsListed; ++Symbol)
			{
				Lengths.push_back(static_cast<uint8>(Literals.LengthOf(Symbol)));
			}
			for (uint32 Symbol = 0; Symbol < DistancesListed; ++Symbol)
			{
				Lengths.push_back(static_cast<uint8>(Distances.LengthOf(Symbol)));
			}
			const std::vector<FCoded> List = ListLengths(Lengths);
			std::array<uint32, LengthCodes> ListCounts{};
			for (const FCoded& Each : List)
			{
				++ListCounts[Each.Code];
			}
			const FCode ListCode(ListCounts, LongestLengthCode);
			uint32 ListCodes = LengthCodes;
			while (ListCodes > 4 && ListCode.LengthOf(CodeLengthOrder[ListCodes - 1]) == 0)
			{
				--ListCodes;
			}

			uint64 Bits = ExtraBits + 14 + ListCodes * 3u;
			for (uint32 Symbol = 0; Symbol < LiteralCodes; ++Symbol)
			{
				Bits += static_cast<uint64>(LiteralCounts[Symbol]) * Literals.LengthOf(Symbol);
			}
			for (uint32 Symbol = 0; Symbol < DistanceCodes; ++Symbol)
			{
				Bits += static_cast<uint64>(DistanceCounts[Symbol]) * Distances.LengthOf(Symbol);
			}
			for (const FCoded& Each : List)
			{
				Bits += ListCode.LengthOf(Each.Code) + Each.ExtraBits;
			}
			if (Bits / 8 >= Bytes.size() + (Bytes.size() / MostStored + 1) * 5)
			{
				PutStored(Writer, Bytes, bLast);
				return;
			}

			Writer.Put(bLast ? 1 : 0, 1);
			Writer.Put(2, 2);
			Writer.Put(LiteralsListed - 257, 5);
			Writer.Put(DistancesListed - 1, 5);
			Writer.Put(ListCodes - 4, 4);
			for (uint32 Each = 0; Each < ListCodes; ++Each)
			{
				Writer.Put(ListCode.LengthOf(CodeLengthOrder[Each]), 3);
			}
			for (const FCoded& Each : List)
			{
				ListCode.Put(Writer, Each.Code);
				Writer.Put(Each.Extra, Each.ExtraBits);
			}
			for (const FToken& Token : Tokens)
			{
				if (Token.Distance == 0)
				{
					Literals.Put(Writer, Token.Value);
					continue;
				}
				const FCoded Length = LengthCode(Token.Value);
				const FCoded Distance = DistanceCode(Token.Distance);
				Literals.Put(Writer, Length.Code);
				Writer.Put(Length.Extra, Length.ExtraBits);
				Distances.Put(Writer, Distance.Code);
				Writer.Put(Distance.Extra, Distance.ExtraBits);
			}
			Literals.Put(Writer, EndOfBlock);
		}
	}

	std::vector<uint8> Deflate(std::span<const uint8> Bytes)
	{
		FBitWriter Writer;
		if (Bytes.empty())
		{
			PutStored(Writer, Bytes, true);
			return Writer.Take();
		}
		FMatcher Matcher(Bytes);
		std::vector<FToken> Tokens;
		Tokens.reserve(TokensInBlock + 1);
		std::size_t BlockStart = 0;
		FToken Next = Matcher.Find(0, 0);
		for (std::size_t At = 0; At < Bytes.size();)
		{
			const FToken Match = Next;
			Matcher.Note(At);
			// Where the next byte begins a longer match, this one goes out by itself.
			Next = Match.Value < LongEnough && At + 1 < Bytes.size() ? Matcher.Find(At + 1, Match.Value) : FToken{};
			if (Match.Value == 0 || Next.Value > Match.Value)
			{
				Tokens.push_back({Bytes[At], 0});
				++At;
			}
			else
			{
				Tokens.push_back(Match);
				const std::size_t End = At + Match.Value;
				for (++At; At < End; ++At)
				{
					Matcher.Note(At);
				}
				Next = At < Bytes.size() ? Matcher.Find(At, 0) : FToken{};
			}
			if (Tokens.size() >= TokensInBlock || At == Bytes.size())
			{
				PutBlock(Writer, Tokens, Bytes.subspan(BlockStart, At - BlockStart), At == Bytes.size());
				Tokens.clear();
				BlockStart = At;
			}
		}
		Writer.ToByte();
		return Writer.Take();
	}
}
