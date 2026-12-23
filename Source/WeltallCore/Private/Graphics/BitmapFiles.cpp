#include "Graphics/BitmapFiles.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>
#include <bit>
#include <string>
#include <vector>

namespace Weltall
{
	namespace
	{
		using LittleEndian::ReadU16;
		using LittleEndian::ReadU32;

		constexpr std::size_t BmpFileHeaderBytes = 14;
		constexpr std::size_t BmpInfoHeaderBytes = 40;
		/** From this size on the header has an alpha mask that counts. */
		constexpr std::size_t BmpHeaderWithAlpha = 108;
		constexpr std::size_t TgaHeaderBytes = 18;
		constexpr int32 MostAcrossBitmap = 65535;

		enum class EBmpPacking : uint32
		{
			None = 0,
			Masks = 3,
			MasksWithAlpha = 6,
		};

		/** The part of a pixel a mask selects, widened to 8 bits; nothing for no mask. */
		uint8 MaskedChannel(uint32 Pixel, uint32 Mask)
		{
			if (Mask == 0)
			{
				return 0;
			}
			const uint64 Most = Mask >> std::countr_zero(Mask);
			const uint64 Value = (Pixel & Mask) >> std::countr_zero(Mask);
			return static_cast<uint8>((Value * 255 + Most / 2) / Most);
		}

		TResult<FImageRgba8> SizedImage(int64 Width, int64 Height, int64 MostPixels)
		{
			if (Width < 1 || Height < 1 || Width > MostAcrossBitmap || Height > MostAcrossBitmap || Width * Height > MostPixels)
			{
				return MakeError("a picture of " + std::to_string(Width) + " x " + std::to_string(Height) + " pixels is not read");
			}
			return FImageRgba8{static_cast<int32>(Width), static_cast<int32>(Height), std::vector<uint8>(static_cast<std::size_t>(Width * Height) * 4)};
		}

		/** What a TGA's pixel or palette entry of Bits bits holds. */
		std::array<uint8, 4> TgaColor(const uint8* From, uint32 Bits, uint32 AlphaBits)
		{
			if (Bits == 8)
			{
				return {From[0], From[0], From[0], 255};
			}
			if (Bits <= 16)
			{
				const uint32 Pixel = static_cast<uint32>(From[0] | From[1] << 8);
				const uint8 Alpha = AlphaBits == 1 && (Pixel & 0x8000) == 0 ? uint8{0} : uint8{255};
				return {MaskedChannel(Pixel, 0x7C00), MaskedChannel(Pixel, 0x3E0), MaskedChannel(Pixel, 0x1F), Alpha};
			}
			return {From[2], From[1], From[0], Bits == 32 ? From[3] : uint8{255}};
		}
	}

	bool IsBmp(std::span<const uint8> File)
	{
		return File.size() >= BmpFileHeaderBytes + BmpInfoHeaderBytes && File[0] == 'B' && File[1] == 'M';
	}

	TResult<FImageRgba8> ReadBmp(std::span<const uint8> File, int64 MostPixels)
	{
		if (!IsBmp(File))
		{
			return MakeError("not a BMP");
		}
		const std::span<const uint8> Header = File.subspan(BmpFileHeaderBytes);
		const std::size_t HeaderBytes = ReadU32(Header, 0);
		const std::size_t PixelsAt = ReadU32(File, 10);
		const int64 Rows = static_cast<int32>(ReadU32(Header, 8));
		const uint32 Bits = ReadU16(Header, 14);
		const EBmpPacking Packing = static_cast<EBmpPacking>(ReadU32(Header, 16));
		const bool bMasks = Packing == EBmpPacking::Masks || Packing == EBmpPacking::MasksWithAlpha;
		const bool bKnown = Bits == 1 || Bits == 4 || Bits == 8 || Bits == 16 || Bits == 24 || Bits == 32;
		if (HeaderBytes < BmpInfoHeaderBytes || HeaderBytes > Header.size() || !bKnown || (Packing != EBmpPacking::None && !(bMasks && Bits % 16 == 0)))
		{
			return MakeError("it is of a kind that is not read");
		}
		TResult<FImageRgba8> Image = SizedImage(static_cast<int32>(ReadU32(Header, 4)), Rows < 0 ? -Rows : Rows, MostPixels);
		if (!Image)
		{
			return Image;
		}
		const std::size_t Width = static_cast<std::size_t>(Image->Width);
		const std::size_t Height = static_cast<std::size_t>(Image->Height);
		const std::size_t RowBytes = (Width * Bits + 31) / 32 * 4;
		if (PixelsAt > File.size() || File.size() - PixelsAt < RowBytes * (Height - 1) + (Width * Bits + 7) / 8)
		{
			return MakeError("it is cut short");
		}

		std::array<uint32, 4> Masks = Bits == 16 ? std::array<uint32, 4>{0x7C00, 0x3E0, 0x1F, 0} : std::array<uint32, 4>{0xFF0000, 0xFF00, 0xFF, 0xFF000000};
		if (bMasks)
		{
			// They follow the oldest header, and are part of the later ones.
			const bool bAlpha = HeaderBytes >= BmpHeaderWithAlpha || Packing == EBmpPacking::MasksWithAlpha;
			if (Header.size() < BmpInfoHeaderBytes + (bAlpha ? 16u : 12u))
			{
				return MakeError("it is cut short");
			}
			for (std::size_t Channel = 0; Channel < 4; ++Channel)
			{
				Masks[Channel] = Channel < 3 || bAlpha ? ReadU32(Header, BmpInfoHeaderBytes + Channel * 4) : 0;
			}
		}
		std::array<std::array<uint8, 4>, 256> Palette{};
		if (Bits <= 8)
		{
			const std::size_t Listed = ReadU32(Header, 32) == 0 ? std::size_t{1} << Bits : ReadU32(Header, 32);
			if (Listed > Palette.size() || Header.size() - HeaderBytes < Listed * 4)
			{
				return MakeError("its palette is damaged");
			}
			for (std::size_t Entry = 0; Entry < Listed; ++Entry)
			{
				const uint8* const From = &Header[HeaderBytes + Entry * 4];
				Palette[Entry] = {From[2], From[1], From[0], 255};
			}
		}

		uint32 AnyAlpha = 0;
		for (std::size_t Y = 0; Y < Height; ++Y)
		{
			const uint8* const Row = &File[PixelsAt + (Rows < 0 ? Y : Height - 1 - Y) * RowBytes];
			uint8* Out = &Image->Pixels[Y * Width * 4];
			for (std::size_t X = 0; X < Width; ++X, Out += 4)
			{
				if (Bits <= 8)
				{
					const std::size_t Bit = X * Bits;
					const uint32 Entry = Row[Bit / 8] >> (8 - Bits - Bit % 8) & ((1u << Bits) - 1);
					std::copy_n(Palette[Entry].begin(), 4, Out);
					continue;
				}
				uint32 Pixel = 0;
				for (std::size_t Byte = 0; Byte < Bits / 8; ++Byte)
				{
					Pixel |= static_cast<uint32>(Row[X * Bits / 8 + Byte]) << (8 * Byte);
				}
				for (std::size_t Channel = 0; Channel < 3; ++Channel)
				{
					Out[Channel] = MaskedChannel(Pixel, Masks[Channel]);
				}
				Out[3] = Masks[3] == 0 || Bits == 24 ? uint8{255} : MaskedChannel(Pixel, Masks[3]);
				AnyAlpha |= Out[3];
			}
		}
		if (Bits == 32 && !bMasks && AnyAlpha == 0)
		{
			for (std::size_t Alpha = 3; Alpha < Image->Pixels.size(); Alpha += 4)
			{
				Image->Pixels[Alpha] = 255;
			}
		}
		return Image;
	}

	bool IsTga(std::span<const uint8> File)
	{
		if (File.size() < TgaHeaderBytes)
		{
			return false;
		}
		const uint32 Kind = File[2] & ~8u;
		const uint32 Bits = File[16];
		const bool bColor = Bits == 15 || Bits == 16 || Bits == 24 || Bits == 32;
		const uint32 EntryBits = File[7];
		const bool bPalette = File[1] == 1 && Bits == 8 && (EntryBits == 15 || EntryBits == 16 || EntryBits == 24 || EntryBits == 32);
		return File[2] <= 11 && ((Kind == 1 && bPalette) || (Kind == 2 && File[1] == 0 && bColor) || (Kind == 3 && File[1] == 0 && Bits == 8));
	}

	TResult<FImageRgba8> ReadTga(std::span<const uint8> File, int64 MostPixels)
	{
		if (!IsTga(File))
		{
			return MakeError("it is of a kind that is not read");
		}
		TResult<FImageRgba8> Image = SizedImage(ReadU16(File, 12), ReadU16(File, 14), MostPixels);
		if (!Image)
		{
			return Image;
		}
		const bool bPacked = (File[2] & 8) != 0;
		const bool bPalette = File[1] == 1;
		const uint32 Bits = File[16];
		const uint32 AlphaBits = File[17] & 15u;
		const bool bFromRight = (File[17] & 0x10) != 0;
		const bool bFromTop = (File[17] & 0x20) != 0;
		std::size_t At = TgaHeaderBytes + File[0];
		std::vector<std::array<uint8, 4>> Palette;
		const std::size_t FirstEntry = ReadU16(File, 3);
		if (bPalette)
		{
			const std::size_t Entries = ReadU16(File, 5);
			const std::size_t EntryBytes = (File[7] + 7u) / 8;
			if (At > File.size() || File.size() - At < Entries * EntryBytes)
			{
				return MakeError("its palette is damaged");
			}
			for (std::size_t Entry = 0; Entry < Entries; ++Entry, At += EntryBytes)
			{
				Palette.push_back(TgaColor(&File[At], File[7], AlphaBits));
			}
		}

		const std::size_t PixelBytes = (Bits + 7) / 8;
		const std::size_t Width = static_cast<std::size_t>(Image->Width);
		const std::size_t Height = static_cast<std::size_t>(Image->Height);
		std::size_t Left = 0;
		bool bRepeat = false;
		std::array<uint8, 4> Color{};
		for (std::size_t Pixel = 0; Pixel < Width * Height; ++Pixel)
		{
			const bool bRunStarts = bPacked && Left == 0;
			if (bRunStarts)
			{
				if (At >= File.size())
				{
					return MakeError("it is cut short");
				}
				bRepeat = (File[At] & 0x80) != 0;
				Left = (File[At] & 0x7Fu) + 1;
				++At;
			}
			if (bRunStarts || !bRepeat)
			{
				if (At > File.size() || File.size() - At < PixelBytes)
				{
					return MakeError("it is cut short");
				}
				Color = TgaColor(&File[At], Bits, AlphaBits);
				if (bPalette)
				{
					const std::size_t Entry = static_cast<std::size_t>(File[At]) - FirstEntry;
					if (Entry >= Palette.size())
					{
						return MakeError("a pixel is past its palette");
					}
					Color = Palette[Entry];
				}
				At += PixelBytes;
			}
			Left -= bPacked ? 1 : 0;
			const std::size_t X = bFromRight ? Width - 1 - Pixel % Width : Pixel % Width;
			const std::size_t Y = bFromTop ? Pixel / Width : Height - 1 - Pixel / Width;
			std::copy(Color.begin(), Color.end(), &Image->Pixels[(Y * Width + X) * 4]);
		}
		return Image;
	}
}
