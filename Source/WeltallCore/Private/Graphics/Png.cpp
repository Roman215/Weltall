#include "Graphics/Png.h"

#include "Chd/ChdBytes.h"
#include "Chd/ChdInflate.h"
#include "Foundation/Crc32.h"
#include "Foundation/Deflate.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace Weltall
{
	namespace
	{
		using Chd::BigEndian::ReadU32;

		constexpr std::array<uint8, 8> PngSignature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
		constexpr std::size_t PngChunkBytes = 12;
		constexpr std::size_t PngHeaderBytes = 13;
		constexpr std::size_t ZlibHeaderSize = 2;
		constexpr std::size_t ZlibCheckSize = 4;

		enum EPngColor : uint8
		{
			PngGray = 0,
			PngRgb = 2,
			PngPalette = 3,
			PngGrayAlpha = 4,
			PngRgba = 6,
		};

		struct FPngHeader
		{
			uint32 Width = 0;
			uint32 Height = 0;
			uint8 Depth = 0;
			uint8 Color = 0;
			bool bInterlaced = false;

			uint32 Channels() const { return Color == PngRgba ? 4 : Color == PngRgb ? 3 : Color == PngGrayAlpha ? 2 : 1; }
			uint32 PixelBits() const { return Channels() * Depth; }
			std::size_t RowBytes(uint32 Pixels) const { return (static_cast<std::size_t>(Pixels) * PixelBits() + 7) / 8; }
		};

		struct FPngChunk
		{
			std::string_view Type;
			std::span<const uint8> Data;
			bool bWhole = false;
		};

		/** The chunk at At, which goes on past it; none where the file ends before. */
		std::optional<FPngChunk> TakePngChunk(std::span<const uint8> File, std::size_t& At)
		{
			if (File.size() < PngChunkBytes || At > File.size() - PngChunkBytes)
			{
				return std::nullopt;
			}
			const std::size_t Length = ReadU32(File, At);
			if (Length > File.size() - PngChunkBytes - At)
			{
				return std::nullopt;
			}
			FPngChunk Chunk;
			Chunk.Type = {reinterpret_cast<const char*>(File.data()) + At + 4, 4};
			Chunk.Data = File.subspan(At + 8, Length);
			Chunk.bWhole = Crc32(File.subspan(At + 4, Length + 4)) == ReadU32(File, At + 8 + Length);
			At += PngChunkBytes + Length;
			return Chunk;
		}

		bool IsPngDepth(uint8 Color, uint8 Depth)
		{
			switch (Color)
			{
			case PngGray:
				return Depth == 1 || Depth == 2 || Depth == 4 || Depth == 8 || Depth == 16;
			case PngPalette:
				return Depth == 1 || Depth == 2 || Depth == 4 || Depth == 8;
			case PngRgb:
			case PngGrayAlpha:
			case PngRgba:
				return Depth == 8 || Depth == 16;
			default:
				return false;
			}
		}

		std::optional<FPngHeader> ReadPngHeader(std::span<const uint8> File)
		{
			std::size_t At = PngSignature.size();
			const std::optional<FPngChunk> Chunk = IsPng(File) ? TakePngChunk(File, At) : std::nullopt;
			if (!Chunk || Chunk->Type != "IHDR" || Chunk->Data.size() != PngHeaderBytes || !Chunk->bWhole)
			{
				return std::nullopt;
			}
			const std::span<const uint8> Data = Chunk->Data;
			const FPngHeader Header{ReadU32(Data, 0), ReadU32(Data, 4), Data[8], Data[9], Data[12] == 1};
			constexpr uint32 MostAcross = 0x7FFFFFFF;
			const bool bSized = Header.Width > 0 && Header.Height > 0 && Header.Width <= MostAcross && Header.Height <= MostAcross;
			return bSized && IsPngDepth(Header.Color, Header.Depth) && Data[10] == 0 && Data[11] == 0 && Data[12] <= 1 ? std::optional(Header) : std::nullopt;
		}

		uint8 PaethOf(int32 Left, int32 Above, int32 Corner)
		{
			const int32 FromLeft = std::abs(Above - Corner);
			const int32 FromAbove = std::abs(Left - Corner);
			const int32 FromCorner = std::abs(Left + Above - 2 * Corner);
			return static_cast<uint8>(FromLeft <= FromAbove && FromLeft <= FromCorner ? Left : FromAbove <= FromCorner ? Above : Corner);
		}

		/** A row as it was before its filter, the bytes a pixel before it given by Step and the row above by Above (zeros for the first). */
		bool UndoPngFilter(uint8 Filter, uint8* Row, const uint8* Above, std::size_t Bytes, std::size_t Step)
		{
			const std::size_t First = std::min(Step, Bytes);
			switch (Filter)
			{
			case 0:
				return true;
			case 1:
				for (std::size_t At = First; At < Bytes; ++At)
				{
					Row[At] = static_cast<uint8>(Row[At] + Row[At - Step]);
				}
				return true;
			case 2:
				for (std::size_t At = 0; At < Bytes; ++At)
				{
					Row[At] = static_cast<uint8>(Row[At] + Above[At]);
				}
				return true;
			case 3:
				for (std::size_t At = 0; At < First; ++At)
				{
					Row[At] = static_cast<uint8>(Row[At] + Above[At] / 2);
				}
				for (std::size_t At = First; At < Bytes; ++At)
				{
					Row[At] = static_cast<uint8>(Row[At] + (Row[At - Step] + Above[At]) / 2);
				}
				return true;
			case 4:
				for (std::size_t At = 0; At < First; ++At)
				{
					Row[At] = static_cast<uint8>(Row[At] + Above[At]);
				}
				for (std::size_t At = First; At < Bytes; ++At)
				{
					Row[At] = static_cast<uint8>(Row[At] + PaethOf(Row[At - Step], Above[At], Above[At - Step]));
				}
				return true;
			default:
				return false;
			}
		}

		/** What a file's other chunks say of its pixels. */
		struct FPngColors
		{
			/** Opaque black where the file's own is shorter. */
			std::array<std::array<uint8, 4>, 256> Palette;
			/** The one colour that is transparent, its channels as the file has them. */
			std::array<uint16, 3> Clear{};
			bool bClear = false;
		};

		uint8 EightBits(uint32 Sixteen)
		{
			return static_cast<uint8>((Sixteen * 255 + 32895) >> 16);
		}

		/** A row's pixels into every Step-th pixel from Out on. */
		void PutPngRow(const FPngHeader& Header, const FPngColors& Colors, const uint8* Row, uint32 Pixels, uint8* Out, std::size_t Step)
		{
			const uint32 Channels = Header.Channels();
			const std::size_t OutStep = Step * 4;
			if (Header.Depth == 8 && Header.Color == PngRgba)
			{
				if (Step == 1)
				{
					std::memcpy(Out, Row, static_cast<std::size_t>(Pixels) * 4);
					return;
				}
				for (uint32 Pixel = 0; Pixel < Pixels; ++Pixel, Row += 4, Out += OutStep)
				{
					std::memcpy(Out, Row, 4);
				}
				return;
			}
			if (Header.Depth <= 8 && Channels == 1)
			{
				const uint32 Most = (1u << Header.Depth) - 1;
				for (uint32 Pixel = 0; Pixel < Pixels; ++Pixel, Out += OutStep)
				{
					const std::size_t Bit = static_cast<std::size_t>(Pixel) * Header.Depth;
					const uint32 Value = Row[Bit / 8] >> (8 - Header.Depth - Bit % 8) & Most;
					if (Header.Color == PngPalette)
					{
						std::memcpy(Out, Colors.Palette[Value].data(), 4);
						continue;
					}
					Out[0] = Out[1] = Out[2] = static_cast<uint8>(Value * 255 / Most);
					Out[3] = Colors.bClear && Value == Colors.Clear[0] ? 0 : 255;
				}
				return;
			}
			const std::size_t PixelBytes = Header.PixelBits() / 8;
			for (uint32 Pixel = 0; Pixel < Pixels; ++Pixel, Row += PixelBytes, Out += OutStep)
			{
				std::array<uint32, 4> Read{};
				for (uint32 Channel = 0; Channel < Channels; ++Channel)
				{
					Read[Channel] = Header.Depth == 16 ? static_cast<uint32>(Row[Channel * 2] << 8 | Row[Channel * 2 + 1]) : Row[Channel];
				}
				const bool bGray = Channels <= 2;
				const bool bClear = Colors.bClear && Read[0] == Colors.Clear[0] && (bGray || (Read[1] == Colors.Clear[1] && Read[2] == Colors.Clear[2]));
				for (uint32 Channel = 0; Channel < 3; ++Channel)
				{
					const uint32 Value = Read[bGray ? 0 : Channel];
					Out[Channel] = Header.Depth == 16 ? EightBits(Value) : static_cast<uint8>(Value);
				}
				const uint32 Alpha = Read[Channels - 1];
				Out[3] = Channels % 2 == 0 ? (Header.Depth == 16 ? EightBits(Alpha) : static_cast<uint8>(Alpha)) : bClear ? 0 : 255;
			}
		}

		/** Where one of an interlaced file's pictures, each a part of the pixels, begins and how far apart its pixels lie; the whole one without. */
		struct FPngPass
		{
			uint32 X = 0;
			uint32 Y = 0;
			uint32 AcrossStep = 1;
			uint32 DownStep = 1;

			uint32 Width(uint32 Whole) const { return Whole > X ? (Whole - X + AcrossStep - 1) / AcrossStep : 0; }
			uint32 Height(uint32 Whole) const { return Whole > Y ? (Whole - Y + DownStep - 1) / DownStep : 0; }
		};

		constexpr std::array<FPngPass, 1> PngWhole{{{0, 0, 1, 1}}};
		constexpr std::array<FPngPass, 7> PngInterlaced{{{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}}};

		/** The transparent colours the chunk names: the palette's alphas, or one colour. */
		void ReadPngClear(const FPngHeader& Header, std::span<const uint8> Data, FPngColors& Colors)
		{
			if (Header.Color == PngPalette)
			{
				for (std::size_t Entry = 0; Entry < std::min<std::size_t>(Data.size(), 256); ++Entry)
				{
					Colors.Palette[Entry][3] = Data[Entry];
				}
				return;
			}
			const std::size_t Channels = Header.Color == PngRgb ? 3 : 1;
			if ((Header.Color != PngRgb && Header.Color != PngGray) || Data.size() != Channels * 2)
			{
				return;
			}
			for (std::size_t Channel = 0; Channel < Channels; ++Channel)
			{
				Colors.Clear[Channel] = static_cast<uint16>(Data[Channel * 2] << 8 | Data[Channel * 2 + 1]);
			}
			Colors.bClear = true;
		}

		void AddPngChunk(std::vector<uint8>& File, std::string_view Type, std::span<const uint8> Data)
		{
			const auto Put = [&File](uint32 Value)
			{
				for (int32 Shift = 24; Shift >= 0; Shift -= 8)
				{
					File.push_back(static_cast<uint8>(Value >> Shift));
				}
			};
			Put(static_cast<uint32>(Data.size()));
			const std::size_t Checked = File.size();
			File.insert(File.end(), Type.begin(), Type.end());
			File.insert(File.end(), Data.begin(), Data.end());
			Put(Crc32(std::span<const uint8>(File).subspan(Checked)));
		}

		uint32 Adler32(std::span<const uint8> Bytes)
		{
			constexpr uint32 Prime = 65521;
			// As many as fit before the sums outgrow 32 bits.
			constexpr std::size_t AtOnce = 5552;
			uint32 A = 1;
			uint32 B = 0;
			while (!Bytes.empty())
			{
				for (const uint8 Byte : Bytes.first(std::min(Bytes.size(), AtOnce)))
				{
					A += Byte;
					B += A;
				}
				A %= Prime;
				B %= Prime;
				Bytes = Bytes.subspan(std::min(Bytes.size(), AtOnce));
			}
			return B << 16 | A;
		}
	}

	bool IsPng(std::span<const uint8> File)
	{
		return File.size() > PngSignature.size() && std::memcmp(File.data(), PngSignature.data(), PngSignature.size()) == 0;
	}

	std::optional<FPngSize> PngSize(std::span<const uint8> File)
	{
		const std::optional<FPngHeader> Header = ReadPngHeader(File);
		return Header ? std::optional(FPngSize{static_cast<int32>(Header->Width), static_cast<int32>(Header->Height)}) : std::nullopt;
	}

	TResult<FImageRgba8> ReadPng(std::span<const uint8> File, int64 MostPixels)
	{
		const std::optional<FPngHeader> Header = ReadPngHeader(File);
		if (!Header)
		{
			return MakeError("not a PNG, or its header is damaged");
		}
		if (static_cast<uint64>(Header->Width) * Header->Height > static_cast<uint64>(MostPixels))
		{
			return MakeError("a picture of " + std::to_string(Header->Width) + " x " + std::to_string(Header->Height) + " pixels is not read");
		}

		FPngColors Colors;
		Colors.Palette.fill({0, 0, 0, 255});
		std::vector<std::span<const uint8>> Parts;
		std::size_t Packed = 0;
		std::size_t At = PngSignature.size();
		for (std::optional<FPngChunk> Chunk = TakePngChunk(File, At); Chunk && Chunk->Type != "IEND"; Chunk = TakePngChunk(File, At))
		{
			const bool bData = Chunk->Type == "IDAT";
			const bool bPalette = Chunk->Type == "PLTE";
			if ((bData || bPalette) && !Chunk->bWhole)
			{
				return MakeError("it is damaged");
			}
			if (bData)
			{
				Parts.push_back(Chunk->Data);
				Packed += Chunk->Data.size();
			}
			else if (bPalette)
			{
				for (std::size_t Entry = 0; Entry < std::min<std::size_t>(Chunk->Data.size() / 3, 256); ++Entry)
				{
					std::memcpy(Colors.Palette[Entry].data(), &Chunk->Data[Entry * 3], 3);
				}
			}
			else if (Chunk->Type == "tRNS" && Chunk->bWhole)
			{
				ReadPngClear(*Header, Chunk->Data, Colors);
			}
		}
		std::vector<uint8> Joined;
		std::span<const uint8> Stream = Parts.size() == 1 ? Parts.front() : std::span<const uint8>();
		if (Parts.size() > 1)
		{
			Joined.reserve(Packed);
			for (const std::span<const uint8> Part : Parts)
			{
				Joined.insert(Joined.end(), Part.begin(), Part.end());
			}
			Stream = Joined;
		}
		if (Stream.size() < ZlibHeaderSize + ZlibCheckSize)
		{
			return MakeError("it is cut short");
		}

		const std::span<const FPngPass> Passes = Header->bInterlaced ? std::span<const FPngPass>(PngInterlaced) : std::span<const FPngPass>(PngWhole);
		std::size_t Bytes = 0;
		for (const FPngPass& Pass : Passes)
		{
			const uint32 Width = Pass.Width(Header->Width);
			Bytes += Width == 0 ? 0 : static_cast<std::size_t>(Pass.Height(Header->Height)) * (Header->RowBytes(Width) + 1);
		}
		std::vector<uint8> Rows(Bytes);
		if (!Chd::FInflater().Inflate(Stream.subspan(ZlibHeaderSize), Rows))
		{
			return MakeError("its pixels cannot be unpacked");
		}

		FImageRgba8 Image{static_cast<int32>(Header->Width), static_cast<int32>(Header->Height), {}};
		Image.Pixels.resize(static_cast<std::size_t>(Header->Width) * Header->Height * 4);
		const std::size_t PixelStep = std::max<std::size_t>(1, Header->PixelBits() / 8);
		uint8* Row = Rows.data();
		for (const FPngPass& Pass : Passes)
		{
			const uint32 Width = Pass.Width(Header->Width);
			const std::size_t RowBytes = Header->RowBytes(Width);
			const std::vector<uint8> Zeros(RowBytes);
			const uint8* Above = Zeros.data();
			for (uint32 Line = 0; Width != 0 && Line < Pass.Height(Header->Height); ++Line, Row += RowBytes + 1)
			{
				if (!UndoPngFilter(Row[0], Row + 1, Above, RowBytes, PixelStep))
				{
					return MakeError("its rows are damaged");
				}
				Above = Row + 1;
				PutPngRow(*Header, Colors, Row + 1, Width, &Image.Pixels[(static_cast<std::size_t>(Pass.Y + Line * Pass.DownStep) * Header->Width + Pass.X) * 4], Pass.AcrossStep);
			}
		}
		return Image;
	}

	std::vector<uint8> WritePng(std::span<const uint8> Rgba, int32 Width, int32 Height)
	{
		constexpr std::size_t Step = 4;
		const std::size_t RowBytes = static_cast<std::size_t>(Width) * Step;
		std::vector<uint8> Rows;
		Rows.reserve((RowBytes + 1) * static_cast<std::size_t>(Height));
		const std::vector<uint8> Zeros(RowBytes);
		std::array<std::vector<uint8>, 5> Filtered;
		Filtered.fill(std::vector<uint8>(RowBytes));
		for (int32 Line = 0; Line < Height; ++Line)
		{
			const uint8* const Row = Rgba.data() + static_cast<std::size_t>(Line) * RowBytes;
			const uint8* const Above = Line == 0 ? Zeros.data() : Row - RowBytes;
			for (std::size_t At = 0; At < RowBytes; ++At)
			{
				const uint8 Left = At < Step ? uint8{0} : Row[At - Step];
				const uint8 Corner = At < Step ? uint8{0} : Above[At - Step];
				Filtered[0][At] = Row[At];
				Filtered[1][At] = static_cast<uint8>(Row[At] - Left);
				Filtered[2][At] = static_cast<uint8>(Row[At] - Above[At]);
				Filtered[3][At] = static_cast<uint8>(Row[At] - (Left + Above[At]) / 2);
				Filtered[4][At] = static_cast<uint8>(Row[At] - PaethOf(Left, Above[At], Corner));
			}
			// The filter that leaves the smallest numbers, which pack best.
			std::size_t Best = 0;
			uint64 Least = ~uint64{0};
			for (std::size_t Filter = 0; Filter < Filtered.size(); ++Filter)
			{
				uint64 Sum = 0;
				for (const uint8 Byte : Filtered[Filter])
				{
					Sum += static_cast<uint64>(std::abs(static_cast<int32>(static_cast<int8>(Byte))));
				}
				if (Sum < Least)
				{
					Least = Sum;
					Best = Filter;
				}
			}
			Rows.push_back(static_cast<uint8>(Best));
			Rows.insert(Rows.end(), Filtered[Best].begin(), Filtered[Best].end());
		}

		std::array<uint8, PngHeaderBytes> Header{};
		for (std::size_t Byte = 0; Byte < 4; ++Byte)
		{
			Header[Byte] = static_cast<uint8>(static_cast<uint32>(Width) >> (24 - 8 * Byte));
			Header[Byte + 4] = static_cast<uint8>(static_cast<uint32>(Height) >> (24 - 8 * Byte));
		}
		Header[8] = 8;
		Header[9] = PngRgba;
		std::vector<uint8> Packed{0x78, 0x9C};
		const std::vector<uint8> Stream = Deflate(Rows);
		Packed.insert(Packed.end(), Stream.begin(), Stream.end());
		const uint32 Check = Adler32(Rows);
		for (int32 Shift = 24; Shift >= 0; Shift -= 8)
		{
			Packed.push_back(static_cast<uint8>(Check >> Shift));
		}
		std::vector<uint8> File(PngSignature.begin(), PngSignature.end());
		AddPngChunk(File, "IHDR", Header);
		AddPngChunk(File, "IDAT", Packed);
		AddPngChunk(File, "IEND", {});
		return File;
	}
}
