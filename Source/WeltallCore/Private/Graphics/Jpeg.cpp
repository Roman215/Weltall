#include "Graphics/Jpeg.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

namespace Weltall
{
	namespace
	{
		constexpr int32 BlockSide = 8;
		constexpr std::size_t BlockCells = 64;
		constexpr std::size_t MostComponents = 3;

		namespace JpegMarker
		{
			constexpr uint8 Baseline = 0xC0;
			constexpr uint8 Extended = 0xC1;
			constexpr uint8 Progressive = 0xC2;
			constexpr uint8 HuffmanTables = 0xC4;
			constexpr uint8 ArithmeticTables = 0xCC;
			constexpr uint8 FirstRestart = 0xD0;
			constexpr uint8 LastRestart = 0xD7;
			constexpr uint8 Start = 0xD8;
			constexpr uint8 End = 0xD9;
			constexpr uint8 Scan = 0xDA;
			constexpr uint8 QuantTables = 0xDB;
			constexpr uint8 RestartInterval = 0xDD;
			constexpr uint8 Jfif = 0xE0;
			constexpr uint8 Adobe = 0xEE;
		}

		/** Where in its block, row by row, each number of a block lies in the order they are written. */
		constexpr std::array<uint8, BlockCells> JpegOrder{0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
			35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

		class FJpegCode
		{
		public:
			/** From how many codes there are of each length and their symbols in order. False when they are too many. */
			bool Build(std::span<const uint8> Counts, std::span<const uint8> InSymbols)
			{
				Symbols.assign(InSymbols.begin(), InSymbols.end());
				uint32 Code = 0;
				uint32 Index = 0;
				for (uint32 Length = 1; Length <= LongestCode; ++Length, Code <<= 1)
				{
					First[Length] = Code;
					FirstIndex[Length] = Index;
					OfLength[Length] = Counts[Length - 1];
					Code += OfLength[Length];
					Index += OfLength[Length];
					if (Code > 1u << Length)
					{
						return false;
					}
				}
				bBuilt = true;
				return true;
			}

			bool IsBuilt() const { return bBuilt; }

			template <typename TBits>
			std::optional<uint8> Read(TBits& Bits) const
			{
				uint32 Code = 0;
				for (uint32 Length = 1; Length <= LongestCode; ++Length)
				{
					Code = Code << 1 | Bits.Bit();
					if (Code - First[Length] < OfLength[Length])
					{
						return Symbols[FirstIndex[Length] + Code - First[Length]];
					}
				}
				return std::nullopt;
			}

		private:
			static constexpr uint32 LongestCode = 16;
			std::vector<uint8> Symbols;
			std::array<uint32, LongestCode + 1> First{};
			std::array<uint32, LongestCode + 1> FirstIndex{};
			std::array<uint32, LongestCode + 1> OfLength{};
			bool bBuilt = false;
		};

		/** A scan's bits, highest first, zeros past its end: at a marker, which a byte FF not followed by 0 begins, or the file's. */
		class FJpegBits
		{
		public:
			FJpegBits(std::span<const uint8> InFile, std::size_t InAt) : File(InFile), At(InAt) {}

			uint32 Bit()
			{
				if (Left == 0)
				{
					Fill();
				}
				--Left;
				return Byte >> Left & 1;
			}

			uint32 Read(uint32 Count)
			{
				uint32 Value = 0;
				for (; Count > 0; --Count)
				{
					Value = Value << 1 | Bit();
				}
				return Value;
			}

			/** A number of Count bits, those of the lower half standing for negative ones. */
			int32 Signed(uint32 Count)
			{
				const int32 Value = static_cast<int32>(Read(Count));
				return Count == 0 || Value >> (Count - 1) != 0 ? Value : Value - (1 << Count) + 1;
			}

			/** Goes on past the next restart marker; false when another marker or the end comes first. */
			bool Restart()
			{
				Left = 0;
				bEnded = false;
				while (At + 1 < File.size())
				{
					if (File[At] == 0xFF && File[At + 1] != 0 && File[At + 1] != 0xFF)
					{
						const uint8 Marker = File[At + 1];
						if (Marker < JpegMarker::FirstRestart || Marker > JpegMarker::LastRestart)
						{
							return false;
						}
						At += 2;
						return true;
					}
					++At;
				}
				return false;
			}

			bool Ended() const { return bEnded; }
			/** Where the scan's bytes ended or the reading has got to. */
			std::size_t Position() const { return At; }

		private:
			void Fill()
			{
				Left = 8;
				Byte = 0;
				if (At >= File.size() || (File[At] == 0xFF && (At + 1 >= File.size() || File[At + 1] != 0)))
				{
					bEnded = true;
					return;
				}
				Byte = File[At];
				At += Byte == 0xFF ? 2 : 1;
			}

			std::span<const uint8> File;
			std::size_t At = 0;
			uint32 Byte = 0;
			uint32 Left = 0;
			bool bEnded = false;
		};

		/** One of the picture's channels: how fine it is, and its blocks' numbers as the scans give them. */
		struct FJpegComponent
		{
			uint8 Id = 0;
			int32 Across = 1;
			int32 Down = 1;
			uint8 Quant = 0;
			/** Its size in samples, and the blocks it takes, those that fill the last units up included. */
			int32 Width = 0;
			int32 Height = 0;
			int32 BlocksWide = 0;
			int32 BlocksHigh = 0;
			std::vector<int16> Numbers;
			std::vector<uint8> Samples;
			uint8 DcCode = 0;
			uint8 AcCode = 0;
			int32 LastDc = 0;

			int16* Block(int32 X, int32 Y) { return &Numbers[(static_cast<std::size_t>(Y) * static_cast<std::size_t>(BlocksWide) + static_cast<std::size_t>(X)) * BlockCells]; }
			int32 Stride() const { return BlocksWide * BlockSide; }
		};

		/** What a progressive picture's scan gives: which of a block's numbers, and which of their bits. */
		struct FJpegScan
		{
			uint32 First = 0;
			uint32 Last = 63;
			uint32 High = 0;
			uint32 Low = 0;
		};

		uint8 ClampSample(int64 Value)
		{
			return static_cast<uint8>(std::clamp<int64>(Value, 0, 255));
		}

		/** The inverse DCT of eight numbers Step apart, as libjpeg's accurate one computes it (Loeffler, Ligtenberg and Moschytz), Shift bits taken off. */
		void InverseDct8(const int64* In, int64* Out, std::size_t Step, uint32 Shift)
		{
			constexpr int64 One = int64{1} << 13;
			const int64 Half = int64{1} << (Shift - 1);
			const int64 Turn = (In[2 * Step] + In[6 * Step]) * 4433;
			const int64 Even2 = Turn - In[6 * Step] * 15137;
			const int64 Even3 = Turn + In[2 * Step] * 6270;
			const int64 Even0 = (In[0] + In[4 * Step]) * One;
			const int64 Even1 = (In[0] - In[4 * Step]) * One;
			const std::array<int64, 4> Evens{Even0 + Even3, Even1 + Even2, Even1 - Even2, Even0 - Even3};

			const int64 A = In[7 * Step];
			const int64 B = In[5 * Step];
			const int64 C = In[3 * Step];
			const int64 D = In[Step];
			const int64 All = (A + C + B + D) * 9633;
			const int64 Z1 = (A + D) * -7373;
			const int64 Z2 = (B + C) * -20995;
			const int64 Z3 = (A + C) * -16069 + All;
			const int64 Z4 = (B + D) * -3196 + All;
			const std::array<int64, 4> Odds{D * 12299 + Z1 + Z4, C * 25172 + Z2 + Z3, B * 16819 + Z2 + Z4, A * 2446 + Z1 + Z3};
			for (std::size_t Each = 0; Each < 4; ++Each)
			{
				Out[Each * Step] = (Evens[Each] + Odds[Each] + Half) >> Shift;
				Out[(7 - Each) * Step] = (Evens[Each] - Odds[Each] + Half) >> Shift;
			}
		}

		class FJpegReader
		{
		public:
			FJpegReader(std::span<const uint8> InFile, int64 InMostPixels) : File(InFile), MostPixels(InMostPixels) {}

			TResult<FImageRgba8> Read()
			{
				std::size_t At = 2;
				bool bScanned = false;
				while (At + 4 <= File.size())
				{
					if (File[At] != 0xFF || File[At + 1] == 0 || File[At + 1] == 0xFF)
					{
						++At;
						continue;
					}
					const uint8 Marker = File[At + 1];
					At += 2;
					if (Marker == JpegMarker::End)
					{
						break;
					}
					if (Marker >= JpegMarker::FirstRestart && Marker <= JpegMarker::Start)
					{
						continue;
					}
					const std::size_t Length = static_cast<std::size_t>(File[At] << 8 | File[At + 1]);
					if (Length < 2 || Length > File.size() - At)
					{
						break;
					}
					const std::span<const uint8> Data = File.subspan(At + 2, Length - 2);
					At += Length;
					if (Marker == JpegMarker::Scan)
					{
						if (Components.empty() || !ReadScan(Data, At))
						{
							return MakeError("a scan of it is damaged");
						}
						bScanned = true;
						continue;
					}
					if (const char* const Wrong = ReadSegment(Marker, Data))
					{
						return MakeError(Wrong);
					}
				}
				if (!bScanned)
				{
					return MakeError("it holds no picture");
				}
				return MakeImage();
			}

		private:
			/** What stops it from being read, null for nothing. */
			const char* ReadSegment(uint8 Marker, std::span<const uint8> Data)
			{
				switch (Marker)
				{
				case JpegMarker::Baseline:
				case JpegMarker::Extended:
				case JpegMarker::Progressive:
					bProgressive = Marker == JpegMarker::Progressive;
					return ReadFrame(Data);
				case JpegMarker::HuffmanTables:
					return ReadCodes(Data) ? nullptr : "its codes are damaged";
				case JpegMarker::QuantTables:
					return ReadQuants(Data) ? nullptr : "its tables are damaged";
				case JpegMarker::RestartInterval:
					Interval = Data.size() >= 2 ? Data[0] << 8 | Data[1] : 0;
					return nullptr;
				case JpegMarker::Jfif:
					bJfif = bJfif || (Data.size() >= 5 && std::memcmp(Data.data(), "JFIF", 5) == 0);
					return nullptr;
				case JpegMarker::Adobe:
					if (Data.size() >= 12 && std::memcmp(Data.data(), "Adobe", 5) == 0)
					{
						AdobeTransform = Data[11];
					}
					return nullptr;
				default:
					return Marker > JpegMarker::Progressive && Marker <= 0xCF && Marker != JpegMarker::ArithmeticTables ? "it is of a kind that is not read" : nullptr;
				}
			}

			const char* ReadFrame(std::span<const uint8> Data)
			{
				if (!Components.empty() || Data.size() < 6)
				{
					return "its header is damaged";
				}
				Height = Data[1] << 8 | Data[2];
				Width = Data[3] << 8 | Data[4];
				const std::size_t Count = Data[5];
				if (Data[0] != 8 || (Count != 1 && Count != MostComponents))
				{
					return "its channels are not read";
				}
				if (Width == 0 || Height == 0 || static_cast<int64>(Width) * Height > MostPixels)
				{
					return "a picture this large is not read";
				}
				if (Data.size() < 6 + Count * 3)
				{
					return "its header is damaged";
				}
				for (std::size_t Each = 0; Each < Count; ++Each)
				{
					FJpegComponent Component;
					Component.Id = Data[6 + Each * 3];
					Component.Across = Data[7 + Each * 3] >> 4;
					Component.Down = Data[7 + Each * 3] & 15;
					Component.Quant = Data[8 + Each * 3];
					if (Component.Across < 1 || Component.Across > 4 || Component.Down < 1 || Component.Down > 4 || Component.Quant > 3)
					{
						return "its header is damaged";
					}
					MostAcross = std::max(MostAcross, Component.Across);
					MostDown = std::max(MostDown, Component.Down);
					Components.push_back(std::move(Component));
				}
				UnitsWide = DivideUp(Width, MostAcross * BlockSide);
				UnitsHigh = DivideUp(Height, MostDown * BlockSide);
				for (FJpegComponent& Component : Components)
				{
					Component.Width = DivideUp(Width * Component.Across, MostAcross);
					Component.Height = DivideUp(Height * Component.Down, MostDown);
					Component.BlocksWide = UnitsWide * Component.Across;
					Component.BlocksHigh = UnitsHigh * Component.Down;
					Component.Numbers.resize(static_cast<std::size_t>(Component.BlocksWide) * static_cast<std::size_t>(Component.BlocksHigh) * BlockCells);
				}
				return nullptr;
			}

			bool ReadCodes(std::span<const uint8> Data)
			{
				while (!Data.empty())
				{
					constexpr std::size_t Lengths = 16;
					if (Data.size() < 1 + Lengths || Data[0] >> 4 > 1 || (Data[0] & 15) > 3)
					{
						return false;
					}
					std::size_t Symbols = 0;
					for (const uint8 Count : Data.subspan(1, Lengths))
					{
						Symbols += Count;
					}
					if (Symbols > 256 || Data.size() < 1 + Lengths + Symbols || !Codes[Data[0] >> 4][Data[0] & 15].Build(Data.subspan(1, Lengths), Data.subspan(1 + Lengths, Symbols)))
					{
						return false;
					}
					Data = Data.subspan(1 + Lengths + Symbols);
				}
				return true;
			}

			bool ReadQuants(std::span<const uint8> Data)
			{
				while (!Data.empty())
				{
					const std::size_t CellBytes = Data[0] >> 4 == 0 ? 1 : 2;
					if ((Data[0] & 15) > 3 || Data.size() < 1 + BlockCells * CellBytes)
					{
						return false;
					}
					std::array<uint16, BlockCells>& Quant = Quants[Data[0] & 15];
					for (std::size_t Cell = 0; Cell < BlockCells; ++Cell)
					{
						const uint8* const From = &Data[1 + Cell * CellBytes];
						Quant[JpegOrder[Cell]] = static_cast<uint16>(CellBytes == 1 ? From[0] : From[0] << 8 | From[1]);
					}
					Data = Data.subspan(1 + BlockCells * CellBytes);
				}
				return true;
			}

			/** A scan, its header in Data and its bits from At on, which goes on past them. */
			bool ReadScan(std::span<const uint8> Data, std::size_t& At)
			{
				const std::size_t Count = Data.empty() ? 0 : Data[0];
				if (Count == 0 || Count > Components.size() || Data.size() < 4 + Count * 2)
				{
					return false;
				}
				std::vector<FJpegComponent*> Drawn;
				for (std::size_t Each = 0; Each < Count; ++Each)
				{
					const auto Named = std::find_if(Components.begin(), Components.end(), [Id = Data[1 + Each * 2]](const FJpegComponent& Component) { return Component.Id == Id; });
					if (Named == Components.end())
					{
						return false;
					}
					Named->DcCode = Data[2 + Each * 2] >> 4 & 3;
					Named->AcCode = Data[2 + Each * 2] & 3;
					Drawn.push_back(&*Named);
				}
				const std::span<const uint8> Range = Data.subspan(1 + Count * 2);
				FJpegScan Scan;
				if (bProgressive)
				{
					Scan = {Range[0], Range[1], static_cast<uint32>(Range[2] >> 4), static_cast<uint32>(Range[2] & 15)};
					if (Scan.First > Scan.Last || Scan.Last > 63 || Scan.High > 13 || Scan.Low > 13 || (Scan.First == 0 && Scan.Last != 0) || (Scan.First != 0 && Count != 1))
					{
						return false;
					}
				}
				for (const FJpegComponent* const Component : Drawn)
				{
					const bool bDc = Scan.First == 0 && Scan.High == 0;
					const bool bAc = Scan.Last != 0;
					if ((bDc && !Codes[0][Component->DcCode].IsBuilt()) || (bAc && !Codes[1][Component->AcCode].IsBuilt()))
					{
						return false;
					}
				}

				FJpegBits Bits(File, At);
				Restarted(Drawn);
				// A scan of one channel holds only the blocks the picture reaches into, one of several whole units of them.
				const bool bAlone = Count == 1;
				const int32 Wide = bAlone ? DivideUp(Drawn[0]->Width, BlockSide) : UnitsWide;
				const int32 High = bAlone ? DivideUp(Drawn[0]->Height, BlockSide) : UnitsHigh;
				int32 UntilRestart = Interval;
				for (int32 Unit = 0; Unit < Wide * High && !Bits.Ended(); ++Unit)
				{
					if (Interval > 0 && UntilRestart-- == 0)
					{
						UntilRestart = Interval - 1;
						Restarted(Drawn);
						if (!Bits.Restart())
						{
							break;
						}
					}
					for (FJpegComponent* const Component : Drawn)
					{
						const int32 Across = bAlone ? 1 : Component->Across;
						const int32 Down = bAlone ? 1 : Component->Down;
						for (int32 Block = 0; Block < Across * Down; ++Block)
						{
							int16* const Numbers = Component->Block(Unit % Wide * Across + Block % Across, Unit / Wide * Down + Block / Across);
							if (!(bProgressive ? ReadPart(Bits, *Component, Scan, Numbers) : ReadBlock(Bits, *Component, Numbers)))
							{
								// What came before is kept, as of a file cut short.
								At = Bits.Position();
								return true;
							}
						}
					}
				}
				At = Bits.Position();
				return true;
			}

			void Restarted(std::span<FJpegComponent* const> Drawn)
			{
				BlocksWithoutMore = 0;
				for (FJpegComponent* const Component : Drawn)
				{
					Component->LastDc = 0;
				}
			}

			bool ReadDc(FJpegBits& Bits, FJpegComponent& Component, uint32 Low, int16* Numbers)
			{
				const std::optional<uint8> Size = Codes[0][Component.DcCode].Read(Bits);
				if (!Size || *Size > 15)
				{
					return false;
				}
				Component.LastDc = static_cast<int16>(Component.LastDc + Bits.Signed(*Size));
				Numbers[0] = static_cast<int16>(static_cast<uint32>(Component.LastDc) << Low);
				return true;
			}

			bool ReadBlock(FJpegBits& Bits, FJpegComponent& Component, int16* Numbers)
			{
				if (!ReadDc(Bits, Component, 0, Numbers))
				{
					return false;
				}
				const FJpegCode& Code = Codes[1][Component.AcCode];
				for (std::size_t Cell = 1; Cell < BlockCells; ++Cell)
				{
					const std::optional<uint8> Symbol = Code.Read(Bits);
					if (!Symbol)
					{
						return false;
					}
					const uint32 Zeros = *Symbol >> 4;
					const uint32 Size = *Symbol & 15;
					if (Size == 0 && Zeros < 15)
					{
						return true;
					}
					Cell += Zeros;
					if (Cell >= BlockCells)
					{
						return false;
					}
					Numbers[JpegOrder[Cell]] = static_cast<int16>(Bits.Signed(Size));
				}
				return true;
			}

			/** What a progressive scan adds to a block. */
			bool ReadPart(FJpegBits& Bits, FJpegComponent& Component, const FJpegScan& Scan, int16* Numbers)
			{
				if (Scan.First == 0)
				{
					if (Scan.High == 0)
					{
						return ReadDc(Bits, Component, Scan.Low, Numbers);
					}
					Numbers[0] = static_cast<int16>(Numbers[0] | static_cast<int32>(Bits.Bit() << Scan.Low));
					return true;
				}
				return Scan.High == 0 ? ReadFirstNumbers(Bits, Component, Scan, Numbers) : RefineNumbers(Bits, Component, Scan, Numbers);
			}

			bool ReadFirstNumbers(FJpegBits& Bits, const FJpegComponent& Component, const FJpegScan& Scan, int16* Numbers)
			{
				if (BlocksWithoutMore > 0)
				{
					--BlocksWithoutMore;
					return true;
				}
				const FJpegCode& Code = Codes[1][Component.AcCode];
				for (std::size_t Cell = Scan.First; Cell <= Scan.Last; ++Cell)
				{
					const std::optional<uint8> Symbol = Code.Read(Bits);
					if (!Symbol)
					{
						return false;
					}
					const uint32 Zeros = *Symbol >> 4;
					const uint32 Size = *Symbol & 15;
					if (Size == 0 && Zeros < 15)
					{
						BlocksWithoutMore = (1u << Zeros) + Bits.Read(Zeros) - 1;
						return true;
					}
					Cell += Zeros;
					if (Cell >= BlockCells)
					{
						return false;
					}
					Numbers[JpegOrder[Cell]] = static_cast<int16>(static_cast<uint32>(Bits.Signed(Size)) << Scan.Low);
				}
				return true;
			}

			/** One more bit of the numbers that are not zero yet, and those that come to be with it. */
			bool RefineNumbers(FJpegBits& Bits, const FJpegComponent& Component, const FJpegScan& Scan, int16* Numbers)
			{
				const int32 Step = 1 << Scan.Low;
				const auto Refine = [&Bits, Step](int16& Number)
				{
					if (Bits.Bit() != 0 && (Number & Step) == 0)
					{
						Number = static_cast<int16>(Number + (Number > 0 ? Step : -Step));
					}
				};
				std::size_t Cell = Scan.First;
				if (BlocksWithoutMore == 0)
				{
					const FJpegCode& Code = Codes[1][Component.AcCode];
					for (; Cell <= Scan.Last; ++Cell)
					{
						const std::optional<uint8> Symbol = Code.Read(Bits);
						if (!Symbol)
						{
							return false;
						}
						uint32 Zeros = *Symbol >> 4;
						int32 New = 0;
						if ((*Symbol & 15) != 0)
						{
							New = Bits.Bit() != 0 ? Step : -Step;
						}
						else if (Zeros < 15)
						{
							BlocksWithoutMore = (1u << Zeros) + Bits.Read(Zeros);
							break;
						}
						for (; Cell <= Scan.Last; ++Cell)
						{
							int16& Number = Numbers[JpegOrder[Cell]];
							if (Number != 0)
							{
								Refine(Number);
								continue;
							}
							if (Zeros == 0)
							{
								Number = static_cast<int16>(New);
								break;
							}
							--Zeros;
						}
					}
				}
				if (BlocksWithoutMore > 0)
				{
					--BlocksWithoutMore;
					for (; Cell <= Scan.Last; ++Cell)
					{
						if (int16& Number = Numbers[JpegOrder[Cell]]; Number != 0)
						{
							Refine(Number);
						}
					}
				}
				return true;
			}

			void MakeSamples(FJpegComponent& Component) const
			{
				const std::array<uint16, BlockCells>& Quant = Quants[Component.Quant];
				Component.Samples.resize(static_cast<std::size_t>(Component.Stride()) * static_cast<std::size_t>(Component.BlocksHigh * BlockSide));
				for (int32 Y = 0; Y < Component.BlocksHigh; ++Y)
				{
					for (int32 X = 0; X < Component.BlocksWide; ++X)
					{
						const int16* const Numbers = Component.Block(X, Y);
						std::array<int64, BlockCells> Cells{};
						for (std::size_t Cell = 0; Cell < BlockCells; ++Cell)
						{
							Cells[Cell] = static_cast<int64>(Numbers[Cell]) * Quant[Cell];
						}
						std::array<int64, BlockCells> Columns{};
						for (std::size_t Column = 0; Column < BlockSide; ++Column)
						{
							InverseDct8(&Cells[Column], &Columns[Column], BlockSide, 11);
						}
						for (std::size_t Row = 0; Row < BlockSide; ++Row)
						{
							std::array<int64, BlockSide> Line{};
							InverseDct8(&Columns[Row * BlockSide], Line.data(), 1, 18);
							uint8* const Out = &Component.Samples[(static_cast<std::size_t>(Y) * BlockSide + Row) * static_cast<std::size_t>(Component.Stride()) + static_cast<std::size_t>(X) * BlockSide];
							for (std::size_t Column = 0; Column < BlockSide; ++Column)
							{
								Out[Column] = ClampSample(Line[Column] + 128);
							}
						}
					}
				}
			}

			/** A channel's row Y of the picture, as wide as it: a coarser channel's samples blended as libjpeg does, where it is half as fine across. */
			void WidenRow(const FJpegComponent& Component, int32 Y, std::vector<uint8>& Out) const
			{
				const auto Row = [&Component](int32 Line) { return &Component.Samples[static_cast<std::size_t>(std::clamp(Line, 0, Component.Height - 1)) * static_cast<std::size_t>(Component.Stride())]; };
				const bool bHalfAcross = MostAcross == Component.Across * 2;
				const bool bWholeDown = MostDown == Component.Down;
				const bool bHalfDown = MostDown == Component.Down * 2;
				if (!bHalfAcross || (!bWholeDown && !bHalfDown) || Component.Width < 3)
				{
					const uint8* const From = Row(Y * Component.Down / MostDown);
					for (int32 X = 0; X < Width; ++X)
					{
						Out[static_cast<std::size_t>(X)] = From[X * Component.Across / MostAcross];
					}
					return;
				}
				const uint8* const Near = Row(bHalfDown ? Y / 2 : Y);
				const uint8* const Far = bHalfDown ? Row(Y % 2 == 0 ? Y / 2 - 1 : Y / 2 + 1) : Near;
				// Three parts of the nearer sample to one of the farther each way, the rounding turned about from pixel to pixel.
				const auto Blend = [Near, Far, bHalfDown](int32 X) { return bHalfDown ? Near[X] * 3 + Far[X] : static_cast<int32>(Near[X]); };
				const int32 Shift = bHalfDown ? 4 : 2;
				const int32 LeftHalf = bHalfDown ? 8 : 1;
				const int32 RightHalf = bHalfDown ? 7 : 2;
				for (int32 X = 0; X < Width; ++X)
				{
					const int32 At = X / 2;
					const int32 Beside = X % 2 == 0 ? At - 1 : At + 1;
					const int32 Here = Blend(At);
					const int32 There = Beside < 0 || Beside >= Component.Width ? Here : Blend(Beside);
					const int32 Half = X % 2 == 0 ? LeftHalf : RightHalf;
					Out[static_cast<std::size_t>(X)] = static_cast<uint8>((Here * 3 + There + Half) >> Shift);
				}
			}

			/** Whether its three channels are red, green and blue rather than brightness and two of colour. */
			bool IsRgb() const
			{
				if (bJfif)
				{
					return false;
				}
				return AdobeTransform ? *AdobeTransform == 0 : Components[0].Id == 'R' && Components[1].Id == 'G' && Components[2].Id == 'B';
			}

			FImageRgba8 MakeImage()
			{
				FImageRgba8 Image{Width, Height, std::vector<uint8>(static_cast<std::size_t>(Width) * static_cast<std::size_t>(Height) * 4, 255)};
				std::array<std::vector<uint8>, MostComponents> Rows;
				for (std::size_t Each = 0; Each < Components.size(); ++Each)
				{
					MakeSamples(Components[Each]);
					Components[Each].Numbers = {};
					Rows[Each].resize(static_cast<std::size_t>(Width));
				}
				const bool bGray = Components.size() == 1;
				const bool bRgb = !bGray && IsRgb();
				uint8* Out = Image.Pixels.data();
				for (int32 Y = 0; Y < Height; ++Y)
				{
					for (std::size_t Each = 0; Each < Components.size(); ++Each)
					{
						WidenRow(Components[Each], Y, Rows[Each]);
					}
					for (std::size_t X = 0; X < static_cast<std::size_t>(Width); ++X, Out += 4)
					{
						const int32 Bright = Rows[0][X];
						if (bGray)
						{
							Out[0] = Out[1] = Out[2] = static_cast<uint8>(Bright);
							continue;
						}
						if (bRgb)
						{
							Out[0] = Rows[0][X];
							Out[1] = Rows[1][X];
							Out[2] = Rows[2][X];
							continue;
						}
						const int32 Blue = Rows[1][X] - 128;
						const int32 Red = Rows[2][X] - 128;
						constexpr int32 HalfUp = 1 << 15;
						Out[0] = ClampSample(Bright + ((91881 * Red + HalfUp) >> 16));
						Out[1] = ClampSample(Bright + ((-22554 * Blue - 46802 * Red + HalfUp) >> 16));
						Out[2] = ClampSample(Bright + ((116130 * Blue + HalfUp) >> 16));
					}
				}
				return Image;
			}

			static int32 DivideUp(int32 Value, int32 By) { return (Value + By - 1) / By; }

			std::span<const uint8> File;
			int64 MostPixels = 0;
			int32 Width = 0;
			int32 Height = 0;
			int32 MostAcross = 1;
			int32 MostDown = 1;
			/** The picture in units, each as many blocks of every channel as it is fine. */
			int32 UnitsWide = 0;
			int32 UnitsHigh = 0;
			int32 Interval = 0;
			bool bProgressive = false;
			bool bJfif = false;
			std::optional<uint8> AdobeTransform;
			std::vector<FJpegComponent> Components;
			std::array<std::array<FJpegCode, 4>, 2> Codes;
			std::array<std::array<uint16, BlockCells>, 4> Quants{};
			/** The blocks still to come that a progressive scan adds nothing new to. */
			uint32 BlocksWithoutMore = 0;
		};
	}

	bool IsJpeg(std::span<const uint8> File)
	{
		return File.size() > 3 && File[0] == 0xFF && File[1] == JpegMarker::Start && File[2] == 0xFF;
	}

	TResult<FImageRgba8> ReadJpeg(std::span<const uint8> File, int64 MostPixels)
	{
		if (!IsJpeg(File))
		{
			return MakeError("not a JPEG");
		}
		return FJpegReader(File, MostPixels).Read();
	}
}
