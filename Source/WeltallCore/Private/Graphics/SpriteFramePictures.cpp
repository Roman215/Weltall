#include "Graphics/SpriteFramePictures.h"

#include "Graphics/PackIndex.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace Weltall
{
	namespace
	{
		/** A part in its frame's own pixels: the rectangle it covers and how its texels lie in it. */
		struct FPlacedPart
		{
			FTexturePage Page;
			FClutPosition Clut;
			int32 FirstU = 0;
			int32 FirstV = 0;
			int32 Width = 0;
			int32 Height = 0;
			bool bAcross = false;
			bool bDown = false;
			std::array<int32, 4> Rect{};
			float Unit = 0.0f;
		};

		int32 Rounded(float Value)
		{
			return static_cast<int32>(std::nearbyint(Value));
		}

		FPlacedPart PlacePart(const FSpriteQuad& Quad)
		{
			FPlacedPart Part;
			Part.Page = FTexturePage::FromPortAttribute(Quad.TexturePage);
			Part.Clut = FClutPosition::FromPortAttribute(Quad.Clut);
			Part.FirstU = std::min<int32>(Quad.U0, Quad.U1);
			Part.FirstV = std::min<int32>(Quad.V0, Quad.V1);
			Part.Width = std::max(1, std::abs(Quad.U1 - Quad.U0));
			Part.Height = std::max(1, std::abs(Quad.V1 - Quad.V0));
			Part.bAcross = (Quad.Corners[1][0] - Quad.Corners[0][0]) * (Quad.U1 - Quad.U0) < 0;
			Part.bDown = (Quad.Corners[2][1] - Quad.Corners[0][1]) * (Quad.V1 - Quad.V0) < 0;
			std::array<float, 2> Least{static_cast<float>(Quad.Corners[0][0]), static_cast<float>(Quad.Corners[0][1])};
			std::array<float, 2> Most = Least;
			for (const FGteVector& Corner : Quad.Corners)
			{
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					Least[Axis] = std::min(Least[Axis], static_cast<float>(Corner[Axis]));
					Most[Axis] = std::max(Most[Axis], static_cast<float>(Corner[Axis]));
				}
			}
			Part.Unit = (Most[0] - Least[0]) / static_cast<float>(Part.Width);
			if (Part.Unit > 0.0f)
			{
				Part.Rect = {Rounded(Least[0] / Part.Unit), Rounded(Least[1] / Part.Unit), Rounded(Most[0] / Part.Unit), Rounded(Most[1] / Part.Unit)};
			}
			return Part;
		}

		/** The part's texels as they face, a 15-bit colour each (0 a hole), row by row. */
		void ReadPart(const FVram& Vram, const FPlacedPart& Part, std::vector<uint16>& Texels)
		{
			Texels.resize(static_cast<std::size_t>(Part.Width) * static_cast<std::size_t>(Part.Height));
			for (int32 Row = 0; Row < Part.Height; ++Row)
			{
				for (int32 Column = 0; Column < Part.Width; ++Column)
				{
					const int32 X = Part.bAcross ? Part.Width - 1 - Column : Column;
					const int32 Y = Part.bDown ? Part.Height - 1 - Row : Row;
					Texels[static_cast<std::size_t>(Y) * static_cast<std::size_t>(Part.Width) + static_cast<std::size_t>(X)] =
						FetchTexel(Vram, Part.Page, Part.Clut, static_cast<uint8>(Part.FirstU + Column), static_cast<uint8>(Part.FirstV + Row));
				}
			}
		}

		/** An 8-bit channel as the packs' tools take it from a 5-bit one. */
		int32 PackChannel(uint32 Colour, uint32 Channel)
		{
			return static_cast<int32>(Colour >> (5 * Channel) & 31) * 255 / 31;
		}

		/** The digest of a part's texels as RGBA after its size, turned across where bTurned. */
		uint64 HashTexels(std::span<const uint16> Texels, int32 Width, int32 Height, bool bTurned)
		{
			uint64 Hash = PackHashNumber(static_cast<uint32>(Height), 4, PackHashNumber(static_cast<uint32>(Width), 4, PackHashStart));
			for (int32 Row = 0; Row < Height; ++Row)
			{
				for (int32 Column = 0; Column < Width; ++Column)
				{
					const uint32 Colour = Texels[static_cast<std::size_t>(Row * Width + (bTurned ? Width - 1 - Column : Column))];
					std::array<uint8, 4> Pixel{};
					if (Colour != 0)
					{
						Pixel = {static_cast<uint8>(PackChannel(Colour, 0)), static_cast<uint8>(PackChannel(Colour, 1)), static_cast<uint8>(PackChannel(Colour, 2)), 255};
					}
					Hash = PackHashBytes(Pixel, Hash);
				}
			}
			return Hash;
		}

		using FNamedPart = std::tuple<int32, int32, int32, int32, uint64>;

		uint64 HashParts(std::vector<FNamedPart>& Parts)
		{
			std::sort(Parts.begin(), Parts.end());
			uint64 Hash = PackHashNumber(Parts.size(), 4, PackHashStart);
			for (const auto& [Left, Top, Right, Bottom, Texels] : Parts)
			{
				for (const int32 Edge : {Left, Top, Right, Bottom})
				{
					Hash = PackHashNumber(static_cast<uint32>(Edge), 4, Hash);
				}
				Hash = PackHashNumber(Texels, 8, Hash);
			}
			return Hash;
		}
	}

	std::optional<FSpriteFrameName> SpriteFrameNameOf(const FVram& Vram, std::span<const FSpriteQuad* const> Parts)
	{
		/** How far two parts' units may differ in a frame of one size. */
		constexpr float Alike = 0.02f;
		if (Parts.empty())
		{
			return std::nullopt;
		}
		FSpriteFrameName Name;
		std::vector<FNamedPart> Shown;
		std::vector<FNamedPart> Turned;
		std::vector<uint16> Texels;
		for (const FSpriteQuad* Quad : Parts)
		{
			const FPlacedPart Part = PlacePart(*Quad);
			if (Quad->Matrix != Parts.front()->Matrix || Part.Unit <= 0.0f || (Name.Unit > 0.0f && std::abs(Part.Unit - Name.Unit) > Name.Unit * Alike))
			{
				return std::nullopt;
			}
			Name.Unit = Name.Unit > 0.0f ? Name.Unit : Part.Unit;
			ReadPart(Vram, Part, Texels);
			const auto& [Left, Top, Right, Bottom] = Part.Rect;
			Shown.emplace_back(Left, Top, Right, Bottom, HashTexels(Texels, Part.Width, Part.Height, false));
			Turned.emplace_back(-Right, Top, -Left, Bottom, HashTexels(Texels, Part.Width, Part.Height, true));
		}
		Name.Shown = HashParts(Shown);
		Name.Turned = HashParts(Turned);
		return Name;
	}

	std::optional<std::array<std::array<float, 2>, 4>> SpriteFrameCorners(const FSpriteQuad& Part, const FSpriteFramePicture& Picture, float Unit)
	{
		const auto From = [&Part](std::size_t Corner, std::size_t Axis) { return static_cast<float>(Part.Corners[Corner][Axis] - Part.Corners[0][Axis]); };
		const float AcrossX = From(1, 0);
		const float AcrossY = From(1, 1);
		const float DownX = From(2, 0);
		const float DownY = From(2, 1);
		const float Area = AcrossX * DownY - AcrossY * DownX;
		if (Area == 0.0f)
		{
			return std::nullopt;
		}
		std::array<std::array<float, 2>, 4> Shares{};
		for (std::size_t Corner = 0; Corner < Shares.size(); ++Corner)
		{
			const float X = static_cast<float>((Corner & 1) != 0 ? Picture.Right : Picture.Left) * Unit - static_cast<float>(Part.Corners[0][0]);
			const float Y = static_cast<float>((Corner & 2) != 0 ? Picture.Bottom : Picture.Top) * Unit - static_cast<float>(Part.Corners[0][1]);
			Shares[Corner] = {(X * DownY - Y * DownX) / Area, (Y * AcrossX - X * AcrossY) / Area};
		}
		return Shares;
	}

	FSpriteFrameColors SpriteFrameColorsUnder(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, const FSpriteFramePicture& Picture)
	{
		FSpriteFrameColors Colors;
		Colors.Width = std::max(0, Picture.Right - Picture.Left);
		Colors.Height = std::max(0, Picture.Bottom - Picture.Top);
		Colors.Pixels.assign(static_cast<std::size_t>(Colors.Width) * static_cast<std::size_t>(Colors.Height), {});
		std::vector<uint16> Texels;
		for (const FSpriteQuad* Quad : Parts)
		{
			const FPlacedPart Part = PlacePart(*Quad);
			ReadPart(Vram, Part, Texels);
			for (int32 Row = 0; Row < Part.Height; ++Row)
			{
				for (int32 Column = 0; Column < Part.Width; ++Column)
				{
					const uint16 Colour = Texels[static_cast<std::size_t>(Row * Part.Width + Column)];
					const int32 Across = Part.Rect[0] + Column - Picture.Left;
					const int32 X = Picture.bTurned ? Colors.Width - 1 - Across : Across;
					const int32 Y = Part.Rect[1] + Row - Picture.Top;
					if (Colour == 0 || X < 0 || Y < 0 || X >= Colors.Width || Y >= Colors.Height)
					{
						continue;
					}
					std::array<uint16, 2>& Pixel = Colors.Pixels[static_cast<std::size_t>(Y * Colors.Width + X)];
					(Pixel[0] == 0 || Pixel[0] == Colour ? Pixel[0] : Pixel[1]) = Colour;
				}
			}
		}
		return Colors;
	}

	void ShiftSpriteFrameColors(FImageRgba8& Image, std::span<const FSpriteColorShift> Shifts, const FSpriteFrameColors& Frame)
	{
		/** How many of the frame's pixels away a colour still counts as shown near a pixel; farther, it counts as one more. */
		constexpr int32 Reach = 3;
		/** What a frame's pixel of distance weighs against the squared distance of two colours, and how fast a farther colour's say fades. */
		constexpr float PerPixel = 1600.0f;
		constexpr float Fade = 800.0f;
		constexpr float LeastSay = 0.001f;
		if (Shifts.empty() || Image.Width <= 0 || Image.Height <= 0)
		{
			return;
		}
		// Which shifts each pixel of the frame shows: those that end in its colour.
		const std::size_t Count = Shifts.size();
		std::vector<std::vector<uint16>> Showing(Frame.Pixels.size());
		for (std::size_t Pixel = 0; Pixel < Frame.Pixels.size(); ++Pixel)
		{
			for (const uint16 Colour : Frame.Pixels[Pixel])
			{
				for (std::size_t Shift = 0; Colour != 0 && Shift < Count; ++Shift)
				{
					const FSpriteColorShift& Entry = Shifts[Shift];
					if (Entry.Color[0] + Entry.By[0] == PackChannel(Colour, 0) && Entry.Color[1] + Entry.By[1] == PackChannel(Colour, 1) &&
						Entry.Color[2] + Entry.By[2] == PackChannel(Colour, 2))
					{
						Showing[Pixel].push_back(static_cast<uint16>(Shift));
					}
				}
			}
		}
		std::vector<float> Away(Count);
		std::vector<float> Cost(Count);
		for (int32 Y = 0; Y < Image.Height; ++Y)
		{
			const float FrameY = (static_cast<float>(Y) + 0.5f) * static_cast<float>(Frame.Height) / static_cast<float>(Image.Height);
			const int32 Row = static_cast<int32>(FrameY);
			for (int32 X = 0; X < Image.Width; ++X)
			{
				uint8* Pixel = &Image.Pixels[(static_cast<std::size_t>(Y) * static_cast<std::size_t>(Image.Width) + static_cast<std::size_t>(X)) * 4];
				if (Pixel[3] == 0)
				{
					continue;
				}
				const float FrameX = (static_cast<float>(X) + 0.5f) * static_cast<float>(Frame.Width) / static_cast<float>(Image.Width);
				const int32 Column = static_cast<int32>(FrameX);
				std::fill(Away.begin(), Away.end(), static_cast<float>((Reach + 1) * (Reach + 1)));
				for (int32 NearRow = std::max(0, Row - Reach); NearRow <= std::min(Frame.Height - 1, Row + Reach); ++NearRow)
				{
					const float Down = std::max({0.0f, static_cast<float>(NearRow) - FrameY, FrameY - static_cast<float>(NearRow + 1)});
					for (int32 NearColumn = std::max(0, Column - Reach); NearColumn <= std::min(Frame.Width - 1, Column + Reach); ++NearColumn)
					{
						const float Across = std::max({0.0f, static_cast<float>(NearColumn) - FrameX, FrameX - static_cast<float>(NearColumn + 1)});
						for (const uint16 Shift : Showing[static_cast<std::size_t>(NearRow * Frame.Width + NearColumn)])
						{
							Away[Shift] = std::min(Away[Shift], Across * Across + Down * Down);
						}
					}
				}
				float Least = 1.0e30f;
				for (std::size_t Shift = 0; Shift < Count; ++Shift)
				{
					float Colour = 0.0f;
					for (std::size_t Channel = 0; Channel < 3; ++Channel)
					{
						const float Apart = static_cast<float>(Pixel[Channel]) - static_cast<float>(Shifts[Shift].Color[Channel]);
						Colour += Apart * Apart;
					}
					Cost[Shift] = Colour + PerPixel * Away[Shift];
					Least = std::min(Least, Cost[Shift]);
				}
				std::array<float, 3> By{};
				float Say = 0.0f;
				for (std::size_t Shift = 0; Shift < Count; ++Shift)
				{
					const float Own = std::exp((Least - Cost[Shift]) / Fade);
					if (Own < LeastSay)
					{
						continue;
					}
					Say += Own;
					for (std::size_t Channel = 0; Channel < 3; ++Channel)
					{
						By[Channel] += Own * static_cast<float>(Shifts[Shift].By[Channel]);
					}
				}
				for (std::size_t Channel = 0; Channel < 3; ++Channel)
				{
					Pixel[Channel] = static_cast<uint8>(std::clamp(static_cast<float>(Pixel[Channel]) + By[Channel] / Say + 0.5f, 0.0f, 255.0f));
				}
			}
		}
	}

	TResult<std::size_t> FSpriteFramePictures::Add(std::string_view Index, std::string_view Table)
	{
		// This pack's numbers of its shifts and files, and theirs here.
		std::unordered_map<uint32, uint32> Numbers;
		const std::size_t WrongShift = EachPackLine(Table, [this, &Numbers](std::string_view Line)
		{
			constexpr uint32 MostColors = 256;
			uint32 Number = 0;
			uint32 Count = 0;
			if (!ReadPackNumber(Line, Number) || !ReadPackNumber(Line, Count) || Number == 0 || Count == 0 || Count > MostColors)
			{
				return false;
			}
			std::vector<FSpriteColorShift> Read(Count);
			for (FSpriteColorShift& Shift : Read)
			{
				for (std::array<int16, 3>* Half : {&Shift.Color, &Shift.By})
				{
					for (int16& Channel : *Half)
					{
						if (!ReadPackNumber(Line, Channel))
						{
							return false;
						}
					}
				}
			}
			Numbers[Number] = static_cast<uint32>(Tables.size());
			Tables.push_back(std::move(Read));
			return true;
		});
		if (WrongShift != 0)
		{
			return MakeError("its table's line " + std::to_string(WrongShift) + " cannot be read");
		}
		std::unordered_map<std::string_view, uint32> Known;
		std::size_t Taken = 0;
		const std::size_t WrongPicture = EachPackLine(Index, [this, &Numbers, &Known, &Taken](std::string_view Line)
		{
			uint64 Name = 0;
			if (!ReadPackNumber(Line, Name, 16))
			{
				return false;
			}
			const std::string_view File = NextPackWord(Line);
			FSpriteFramePicture Picture;
			uint32 Turned = 0;
			uint32 Shifts = 0;
			if (File.empty() || !ReadPackNumber(Line, Picture.Left) || !ReadPackNumber(Line, Picture.Top) || !ReadPackNumber(Line, Picture.Right) ||
				!ReadPackNumber(Line, Picture.Bottom) || !ReadPackNumber(Line, Turned) || !ReadPackNumber(Line, Shifts) || Picture.Right <= Picture.Left ||
				Picture.Bottom <= Picture.Top || (Shifts != 0 && !Numbers.contains(Shifts)))
			{
				return false;
			}
			Picture.bTurned = Turned != 0;
			Picture.Shifts = Shifts != 0 ? Numbers[Shifts] : 0;
			const auto [At, bNew] = Known.try_emplace(File, static_cast<uint32>(Files.size()));
			if (bNew)
			{
				Files.emplace_back(File);
			}
			Picture.File = At->second;
			Taken += Pictures.try_emplace(Name, Picture).second ? 1 : 0;
			return true;
		});
		if (WrongPicture != 0)
		{
			return MakeError("its index's line " + std::to_string(WrongPicture) + " cannot be read");
		}
		return Taken;
	}

	std::optional<FSpriteFramePicture> FSpriteFramePictures::Find(const FSpriteFrameName& Name) const
	{
		if (const auto Found = Pictures.find(Name.Shown); Found != Pictures.end())
		{
			return Found->second;
		}
		const auto Other = Pictures.find(Name.Turned);
		if (Other == Pictures.end())
		{
			return std::nullopt;
		}
		FSpriteFramePicture Picture = Other->second;
		Picture.bTurned = !Picture.bTurned;
		Picture.Left = static_cast<int16>(-Other->second.Right);
		Picture.Right = static_cast<int16>(-Other->second.Left);
		return Picture;
	}

	std::span<const FSpriteColorShift> FSpriteFramePictures::Shifts(uint32 Number) const
	{
		return Number < Tables.size() ? std::span<const FSpriteColorShift>(Tables[Number]) : std::span<const FSpriteColorShift>();
	}
}
