#include "Graphics/SpriteFramePictures.h"

#include "Graphics/PackIndex.h"
#include "Graphics/SpriteFrameParts.h"
#include "Graphics/SpriteFramePoses.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <unordered_set>

namespace Weltall
{
	namespace
	{
		int32 Rounded(float Value)
		{
			return static_cast<int32>(std::nearbyint(Value));
		}

		/** The rectangle a level part covers in its frame's own pixels, and how large one is; none for a part without an area. */
		struct FPartPlace
		{
			std::array<int32, 4> Rect{};
			float Unit = 0.0f;
		};

		std::optional<FPartPlace> PlaceOf(const FSpriteFramePart& Part)
		{
			const auto [Left, Top, Right, Bottom] = Part.Edges();
			if (Right <= Left || Bottom <= Top)
			{
				return std::nullopt;
			}
			const float Unit = (Right - Left) / static_cast<float>(Part.Width);
			return FPartPlace{{Rounded(Left / Unit), Rounded(Top / Unit), Rounded(Right / Unit), Rounded(Bottom / Unit)}, Unit};
		}

		/** Whether a level part's texels run against its frame's own axes across and down. */
		bool RunsAcross(const FSpriteFramePart& Part) { return (Part.Corners[1][0] < Part.Corners[0][0]) != Part.bFromSecondColumn; }
		bool RunsDown(const FSpriteFramePart& Part) { return (Part.Corners[2][1] < Part.Corners[0][1]) != Part.bFromSecondRow; }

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

	std::optional<FSpriteCorners> SpritePartCorners(const FGteMatrix& First, const FSpriteQuad& Part, int32 Across)
	{
		/** The packs' tools keep the corners another matrix places to a hundredth. */
		constexpr float Kept = 100.0f;
		FSpriteCorners Corners{};
		const float A = First.M[0][0];
		const float B = First.M[0][1];
		const float C = First.M[1][0];
		const float D = First.M[1][1];
		const float Area = A * D - B * C;
		const bool bOwn = Part.Matrix.M == First.M && Part.Matrix.T == First.T;
		if (!bOwn && std::abs(Area) <= 1.0f)
		{
			return std::nullopt;
		}
		for (std::size_t Corner = 0; Corner < Corners.size(); ++Corner)
		{
			FGteVector At = Part.Corners[Corner];
			At[0] = static_cast<int16>(At[0] + Across);
			if (bOwn)
			{
				Corners[Corner] = {static_cast<float>(At[0]), static_cast<float>(At[1])};
				continue;
			}
			const std::array<float, 3> Seen = ViewPoint(Part.Matrix, At);
			const float X = (Seen[0] - static_cast<float>(First.T[0])) * static_cast<float>(FGteMatrix::One);
			const float Y = (Seen[1] - static_cast<float>(First.T[1])) * static_cast<float>(FGteMatrix::One);
			Corners[Corner] = {std::nearbyint((D * X - B * Y) / Area * Kept) / Kept, std::nearbyint((A * Y - C * X) / Area * Kept) / Kept};
		}
		return Corners;
	}

	std::optional<FSpriteFrameName> SpriteFrameNameOf(const FVram& Vram, std::span<const FSpriteQuad* const> Quads, EVramUnits Whose)
	{
		/** How far two parts' units may differ in a frame of one size. */
		constexpr float Alike = 0.02f;
		const std::optional<std::vector<FSpriteFramePart>> Parts = SpriteFramePartsOf(Quads);
		if (!Parts)
		{
			return std::nullopt;
		}
		FSpriteFrameName Name;
		// The pixels are the level parts', which a turned one is measured in.
		for (const FSpriteFramePart& Part : *Parts)
		{
			const auto Place = Part.IsLevel() ? PlaceOf(Part) : std::nullopt;
			if (Place)
			{
				Name.Unit = Place->Unit;
				break;
			}
		}
		if (Name.Unit <= 0.0f)
		{
			return std::nullopt;
		}
		std::vector<FNamedPart> Shown;
		std::vector<FNamedPart> Turned;
		std::vector<uint16> Texels;
		for (const FSpriteFramePart& Part : *Parts)
		{
			if (!Part.IsLevel())
			{
				// By its corners, and its texels as they lie.
				ReadSpritePart(Vram, Part, false, false, Texels, Whose);
				const uint64 Lying = HashSpriteTexels(Texels, Part.Width, Part.Height);
				for (const int32 Facing : {1, -1})
				{
					std::array<std::array<int32, 2>, 4> At{};
					for (std::size_t Corner = 0; Corner < At.size(); ++Corner)
					{
						At[Corner] = {Facing * Rounded(Part.Corners[Corner][0] / Name.Unit), Rounded(Part.Corners[Corner][1] / Name.Unit)};
					}
					uint64 Hash = Lying;
					for (const int32 Value : {At[1][0], At[1][1], At[2][0], At[2][1]})
					{
						Hash = PackHashNumber(static_cast<uint32>(Value), 4, Hash);
					}
					(Facing == 1 ? Shown : Turned).emplace_back(At[0][0], At[0][1], At[3][0], At[3][1], Hash);
				}
				continue;
			}
			const std::optional<FPartPlace> Place = PlaceOf(Part);
			if (!Place)
			{
				// It shows nothing.
				continue;
			}
			if (std::abs(Place->Unit - Name.Unit) > Name.Unit * Alike)
			{
				return std::nullopt;
			}
			ReadSpritePart(Vram, Part, RunsAcross(Part), RunsDown(Part), Texels, Whose);
			const auto& [Left, Top, Right, Bottom] = Place->Rect;
			Shown.emplace_back(Left, Top, Right, Bottom, HashSpriteTexels(Texels, Part.Width, Part.Height));
			Turned.emplace_back(-Right, Top, -Left, Bottom, HashSpriteTexels(Texels, Part.Width, Part.Height, true));
		}
		Name.Shown = HashParts(Shown);
		Name.Turned = HashParts(Turned);
		return Name;
	}

	bool SpriteFrameBlends(const FVram& Vram, std::span<const FSpriteQuad* const> Quads)
	{
		constexpr uint16 Blending = 0x8000;
		std::size_t Shown = 0;
		std::size_t Blended = 0;
		std::vector<uint16> Texels;
		for (const FSpriteFramePart& Part : SpriteFramePartsOf(Quads).value_or(std::vector<FSpriteFramePart>()))
		{
			ReadSpritePart(Vram, Part, false, false, Texels);
			for (const uint16 Texel : Texels)
			{
				Shown += Texel != 0 ? 1 : 0;
				Blended += (Texel & Blending) != 0 ? 1 : 0;
			}
		}
		return Blended * 2 > Shown;
	}

	FSpriteCorners SpriteFrameCorners(const FSpriteFramePicture& Picture, float Unit)
	{
		FSpriteCorners Corners{};
		for (std::size_t Corner = 0; Corner < Corners.size(); ++Corner)
		{
			const bool bRight = ((Corner & 1) != 0) != Picture.bTurned;
			Corners[Corner] = {static_cast<float>(bRight ? Picture.Right : Picture.Left) * Unit, static_cast<float>((Corner & 2) != 0 ? Picture.Bottom : Picture.Top) * Unit};
		}
		return Corners;
	}

	std::optional<FSpriteCorners> SharesOfSpritePart(const FSpriteCorners& Part, const FSpriteCorners& Corners)
	{
		const float AcrossX = Part[1][0] - Part[0][0];
		const float AcrossY = Part[1][1] - Part[0][1];
		const float DownX = Part[2][0] - Part[0][0];
		const float DownY = Part[2][1] - Part[0][1];
		const float Area = AcrossX * DownY - AcrossY * DownX;
		if (Area == 0.0f)
		{
			return std::nullopt;
		}
		FSpriteCorners Shares{};
		for (std::size_t Corner = 0; Corner < Shares.size(); ++Corner)
		{
			const float X = Corners[Corner][0] - Part[0][0];
			const float Y = Corners[Corner][1] - Part[0][1];
			Shares[Corner] = {(X * DownY - Y * DownX) / Area, (Y * AcrossX - X * AcrossY) / Area};
		}
		return Shares;
	}

	FSpriteFrameColors SpriteFrameColorsUnder(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, const FSpriteFramePicture& Picture, EVramUnits Whose)
	{
		FSpriteFrameColors Colors;
		Colors.Width = std::max(0, Picture.Right - Picture.Left);
		Colors.Height = std::max(0, Picture.Bottom - Picture.Top);
		Colors.Pixels.assign(static_cast<std::size_t>(Colors.Width) * static_cast<std::size_t>(Colors.Height), {});
		std::vector<uint16> Texels;
		for (const FSpriteFramePart& Part : SpriteFramePartsOf(Parts).value_or(std::vector<FSpriteFramePart>()))
		{
			const auto Place = Part.IsLevel() ? PlaceOf(Part) : std::nullopt;
			if (!Place)
			{
				continue;
			}
			ReadSpritePart(Vram, Part, RunsAcross(Part), RunsDown(Part), Texels, Whose);
			for (int32 Row = 0; Row < Part.Height; ++Row)
			{
				for (int32 Column = 0; Column < Part.Width; ++Column)
				{
					const uint16 Colour = Texels[static_cast<std::size_t>(Row * Part.Width + Column)];
					const int32 Across = Place->Rect[0] + Column - Picture.Left;
					const int32 X = Picture.bTurned ? Colors.Width - 1 - Across : Across;
					const int32 Y = Place->Rect[1] + Row - Picture.Top;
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

	struct FSpriteFramePictures::FReading
	{
		std::unordered_map<uint32, uint32> Shifts;
		std::unordered_map<std::string_view, uint32> Files;
		std::unordered_map<std::string_view, uint32> Groups;
		/** Each group's files, the group in the high half. */
		std::unordered_set<uint64> Joined;
		std::size_t Taken = 0;
	};

	FSpriteFramePictures::FSpriteFramePictures() : ByParts(std::make_unique<FSpriteFramePoses>()) {}

	FSpriteFramePictures::~FSpriteFramePictures() = default;

	bool FSpriteFramePictures::ReadShifts(std::string_view Line, FReading& Reading)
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
		Reading.Shifts[Number] = static_cast<uint32>(Tables.size());
		Tables.push_back(std::move(Read));
		return true;
	}

	bool FSpriteFramePictures::ReadPlace(std::string_view& Line, FReading& Reading, FSpriteFramePicture& Picture)
	{
		const std::string_view File = NextPackWord(Line);
		if (File.empty() || !ReadPackNumber(Line, Picture.Left) || !ReadPackNumber(Line, Picture.Top) || !ReadPackNumber(Line, Picture.Right) ||
			!ReadPackNumber(Line, Picture.Bottom) || Picture.Right <= Picture.Left || Picture.Bottom <= Picture.Top)
		{
			return false;
		}
		const auto [At, bNew] = Reading.Files.try_emplace(File, static_cast<uint32>(Files.size()));
		if (bNew)
		{
			Files.emplace_back(File);
		}
		Picture.File = At->second;
		return true;
	}

	void FSpriteFramePictures::Join(std::string_view GroupName, FReading& Reading, FSpriteFramePicture& Picture)
	{
		if (GroupName.empty())
		{
			return;
		}
		const auto [At, bNew] = Reading.Groups.try_emplace(GroupName, static_cast<uint32>(Groups.size()));
		if (bNew)
		{
			Groups.emplace_back();
		}
		Picture.Group = At->second;
		if (Picture.Shifts == 0 && Reading.Joined.insert(static_cast<uint64>(Picture.Group) << 32 | Picture.File).second)
		{
			Groups[Picture.Group].push_back(Picture);
		}
	}

	bool FSpriteFramePictures::ReadPicture(std::string_view Line, FReading& Reading)
	{
		uint64 Name = 0;
		FSpriteFramePicture Picture;
		uint32 Turned = 0;
		uint32 Shifts = 0;
		if (!ReadPackNumber(Line, Name, 16) || !ReadPlace(Line, Reading, Picture) || !ReadPackNumber(Line, Turned) || !ReadPackNumber(Line, Shifts) ||
			(Shifts != 0 && !Reading.Shifts.contains(Shifts)))
		{
			return false;
		}
		Picture.bTurned = Turned != 0;
		Picture.Shifts = Shifts != 0 ? Reading.Shifts[Shifts] : 0;
		Join(NextPackWord(Line), Reading, Picture);
		Reading.Taken += Pictures.try_emplace(Name, Picture).second ? 1 : 0;
		return true;
	}

	bool FSpriteFramePictures::ReadPose(std::string_view Line, FReading& Reading)
	{
		constexpr uint32 MostParts = 256;
		uint64 Parts = 0;
		FSpriteFramePose Pose;
		if (!ReadPackNumber(Line, Parts, 16) || !ReadPlace(Line, Reading, Pose.Picture))
		{
			return false;
		}
		Join(NextPackWord(Line), Reading, Pose.Picture);
		uint32 Count = 0;
		if (!ReadPackNumber(Line, Count) || Count == 0 || Count > MostParts)
		{
			return false;
		}
		Pose.Parts.resize(Count);
		for (FSpriteFramePose::FPart& Part : Pose.Parts)
		{
			if (!ReadPackNumber(Line, Part.Shown, 16))
			{
				return false;
			}
			for (int16& Edge : Part.Edges)
			{
				if (!ReadPackNumber(Line, Edge))
				{
					return false;
				}
			}
			if (!ReadPackNumber(Line, Part.Way) || Part.Way > 3 || Part.Edges[2] <= Part.Edges[0] || Part.Edges[3] <= Part.Edges[1])
			{
				return false;
			}
		}
		Pose.bDrawnTurned = NextPackWord(Line) == "posed";
		for (std::size_t Part = 0; Pose.bDrawnTurned && Part < Pose.Parts.size(); ++Part)
		{
			if (!ReadPackDecimal(Line, Pose.Parts[Part].Middle[0]) || !ReadPackDecimal(Line, Pose.Parts[Part].Middle[1]))
			{
				return false;
			}
		}
		ByParts->Add(Parts, std::move(Pose));
		return true;
	}

	TResult<std::size_t> FSpriteFramePictures::Add(const FSpriteFrameLists& Lists)
	{
		FReading Reading;
		const auto Wrong = [](std::string_view List, std::size_t Line) { return MakeError("its " + std::string(List) + "'s line " + std::to_string(Line) + " cannot be read"); };
		if (const std::size_t Line = EachPackLine(Lists.Table, [&](std::string_view Text) { return ReadShifts(Text, Reading); }); Line != 0)
		{
			return Wrong("table", Line);
		}
		if (const std::size_t Line = EachPackLine(Lists.Index, [&](std::string_view Text) { return ReadPicture(Text, Reading); }); Line != 0)
		{
			return Wrong("index", Line);
		}
		if (const std::size_t Line = EachPackLine(Lists.Parts, [&](std::string_view Text) { return ReadPose(Text, Reading); }); Line != 0)
		{
			return Wrong("list of parts", Line);
		}
		return Reading.Taken;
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

	std::span<const FSpriteFramePicture> FSpriteFramePictures::Group(uint32 Number) const
	{
		return Number < Groups.size() ? std::span<const FSpriteFramePicture>(Groups[Number]) : std::span<const FSpriteFramePicture>();
	}
}
