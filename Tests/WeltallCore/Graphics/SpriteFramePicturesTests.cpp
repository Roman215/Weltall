#include "Graphics/SpriteFramePictures.h"
#include "Graphics/TextureRegion.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

using namespace Weltall;

namespace
{
	constexpr uint16 PageOfTexels = 0x0005;
	constexpr uint16 ClutRow = 480;

	/** A direct page's texels at (320, 0) through no CLUT: colour 1 + u + 32 v, texel (3, 0) a hole. */
	FVram Texels()
	{
		FVram Vram;
		FVramImage Image{{320, 0, 64, 32}, {}};
		for (uint16 V = 0; V < 32; ++V)
		{
			for (uint16 U = 0; U < 64; ++U)
			{
				Image.Units.push_back(static_cast<uint16>(U == 3 && V == 0 ? 0 : 1 + U + 32 * V));
			}
		}
		Vram.Upload(Image);
		return Vram;
	}

	/** Width x Height texels from (U, V) placed at (X, Y) in pixels of Unit, their first column at the right where bAcross. */
	FSpriteQuad Part(int32 X, int32 Y, int32 U, int32 V, int32 Width, int32 Height, bool bAcross = false, int32 Unit = 8)
	{
		FSpriteQuad Quad;
		Quad.Matrix = FGteMatrix::Identity();
		const auto Corner = [Unit](int32 At, int32 Down) { return FGteVector{static_cast<int16>(At * Unit), static_cast<int16>(Down * Unit), 0}; };
		const int32 First = bAcross ? X + Width : X;
		const int32 Second = bAcross ? X : X + Width;
		Quad.Corners = {Corner(First, Y), Corner(Second, Y), Corner(First, Y + Height), Corner(Second, Y + Height)};
		Quad.U0 = static_cast<int16>(U);
		Quad.U1 = static_cast<int16>(U + Width);
		Quad.V0 = static_cast<int16>(V);
		Quad.V1 = static_cast<int16>(V + Height);
		Quad.TexturePage = PageOfTexels | 2 << 7;
		Quad.Clut = ClutRow << 6;
		return Quad;
	}

	std::optional<FSpriteFrameName> NameOf(const FVram& Vram, const std::vector<FSpriteQuad>& Quads)
	{
		std::vector<const FSpriteQuad*> Parts;
		for (const FSpriteQuad& Quad : Quads)
		{
			Parts.push_back(&Quad);
		}
		return SpriteFrameNameOf(Vram, Parts);
	}
}

TEST_CASE("A sprite's frame is named by what its parts show and where, in any order and from anywhere", "[Graphics]")
{
	const FVram Vram = Texels();
	const std::vector<FSpriteQuad> Frame{Part(-4, -20, 0, 0, 8, 12), Part(-6, -8, 16, 4, 12, 8)};
	const auto Name = NameOf(Vram, Frame);
	REQUIRE(Name);
	CHECK(Name->Unit == 8.0f);
	CHECK(Name->Shown != Name->Turned);
	CHECK(NameOf(Vram, {Frame[1], Frame[0]})->Shown == Name->Shown);
	// At another size on the field, the same pixels.
	const std::vector<FSpriteQuad> Smaller{Part(-4, -20, 0, 0, 8, 12, false, 4), Part(-6, -8, 16, 4, 12, 8, false, 4)};
	CHECK(NameOf(Vram, Smaller)->Shown == Name->Shown);
	// Its texels lying elsewhere in VRAM.
	FVram Moved;
	FVramImage Copy{{330, 40, 32, 32}, {}};
	for (int32 V = 0; V < 32; ++V)
	{
		for (int32 U = 0; U < 32; ++U)
		{
			Copy.Units.push_back(Vram.At(320 + U, V));
		}
	}
	Moved.Upload(Copy);
	CHECK(NameOf(Moved, {Part(-4, -20, 10, 40, 8, 12), Part(-6, -8, 26, 44, 12, 8)})->Shown == Name->Shown);

	// Facing the other way it is another frame, whose own turned name is this one's.
	const auto Turned = NameOf(Vram, {Part(-4, -20, 0, 0, 8, 12, true), Part(-6, -8, 16, 4, 12, 8, true)});
	REQUIRE(Turned);
	CHECK(Turned->Shown == Name->Turned);
	CHECK(Turned->Turned == Name->Shown);

	// Drawn beside where the original has it, a part is named by the original's place.
	std::vector<FSpriteQuad> Placed{Frame[0], Part(-8, -8, 16, 4, 12, 8)};
	CHECK(NameOf(Vram, Placed)->Shown != Name->Shown);
	Placed[1].OriginalAcross = 2 * 8;
	CHECK(NameOf(Vram, Placed)->Shown == Name->Shown);
	CHECK(NameOf(Vram, Placed)->Turned == Name->Turned);

	CHECK(NameOf(Vram, {Part(-4, -20, 1, 0, 8, 12), Frame[1]})->Shown != Name->Shown);
	CHECK(NameOf(Vram, {Part(-3, -20, 0, 0, 8, 12), Frame[1]})->Shown != Name->Shown);
	CHECK_FALSE(NameOf(Vram, {}));
	CHECK_FALSE(NameOf(Vram, {Frame[0], Part(-6, -8, 16, 4, 12, 8, false, 9)}));
	CHECK_FALSE(NameOf(Vram, {Frame[0], Part(-3, -8, 16, 4, 6, 8), Part(-6, -8, 16, 4, 12, 8, false, 9)}));

	// A part without an area shows nothing.
	FSpriteQuad Flat = Part(3, 3, 8, 8, 4, 4);
	Flat.Corners[2] = Flat.Corners[0];
	Flat.Corners[3] = Flat.Corners[1];
	CHECK(NameOf(Vram, {Frame[0], Frame[1], Flat})->Shown == Name->Shown);
}

TEST_CASE("A part placed by a matrix of its own counts where that puts it among the others", "[Graphics]")
{
	const FVram Vram = Texels();
	const std::vector<FSpriteQuad> Frame{Part(-4, -20, 0, 0, 8, 12), Part(-6, -8, 16, 4, 12, 8)};
	const auto Name = NameOf(Vram, Frame);
	REQUIRE(Name);
	std::vector<FSpriteQuad> Apart{Frame[0], Part(-3, -9, 16, 4, 12, 8)};
	Apart[1].Matrix.T = {-24, 8, 0};
	CHECK(NameOf(Vram, Apart)->Shown == Name->Shown);
	// The whole sprite at another place, half as large, changes nothing.
	for (FSpriteQuad& Quad : Apart)
	{
		const std::array<int32, 3> From = Quad.Matrix.T;
		Quad.Matrix.M = {{{FGteMatrix::One / 2, 0, 0}, {0, FGteMatrix::One / 2, 0}, {0, 0, FGteMatrix::One}}};
		Quad.Matrix.T = {100 + From[0] / 2, 50 + From[1] / 2, 1000};
	}
	CHECK(NameOf(Vram, Apart)->Shown == Name->Shown);

	// Turned among the others, it is another frame, named by its corners; facing the other way it has the turned name.
	std::vector<FSpriteQuad> Turned = Frame;
	Turned[1].Matrix.M = {{{0, -FGteMatrix::One, 0}, {FGteMatrix::One, 0, 0}, {0, 0, FGteMatrix::One}}};
	const auto TurnedName = NameOf(Vram, Turned);
	REQUIRE(TurnedName);
	CHECK(TurnedName->Shown != Name->Shown);
	CHECK(TurnedName->Unit == 8.0f);
	std::vector<FSpriteQuad> Facing = Turned;
	for (FSpriteQuad& Quad : Facing)
	{
		for (FGteVector& Corner : Quad.Corners)
		{
			Corner = {static_cast<int16>(-Corner[0]), Corner[1], 0};
		}
	}
	Facing[1].Matrix.M = {{{0, FGteMatrix::One, 0}, {-FGteMatrix::One, 0, 0}, {0, 0, FGteMatrix::One}}};
	CHECK(NameOf(Vram, Facing)->Shown == TurnedName->Turned);
	CHECK(NameOf(Vram, Facing)->Turned == TurnedName->Shown);
	// Nothing upright to measure it by, or its first part seen edge on.
	FSpriteQuad Leaning = Frame[0];
	Leaning.Corners[1][1] += 8;
	Leaning.Corners[3][1] += 8;
	CHECK_FALSE(NameOf(Vram, {Leaning}));
	FSpriteQuad EdgeOn = Frame[0];
	EdgeOn.Matrix.M = {{{0, 0, FGteMatrix::One}, {0, FGteMatrix::One, 0}, {FGteMatrix::One, 0, 0}}};
	CHECK_FALSE(NameOf(Vram, {EdgeOn, Frame[1]}));
}

TEST_CASE("A frame blends where most of its texels do", "[Graphics]")
{
	FVram Vram;
	Vram.Upload({{320, 0, 4, 1}, {0x8001, 0x8002, 0x0003, 0}});
	const FSpriteQuad Most = Part(0, 0, 0, 0, 4, 1);
	const FSpriteQuad Half = Part(0, 0, 1, 0, 2, 1);
	const std::array<const FSpriteQuad*, 1> Blending{&Most};
	const std::array<const FSpriteQuad*, 1> Plain{&Half};
	CHECK(SpriteFrameBlends(Vram, Blending));
	CHECK_FALSE(SpriteFrameBlends(Vram, Plain));
}

TEST_CASE("An index gives a frame its picture, or the picture of the frame facing the other way", "[Graphics]")
{
	FSpriteFramePictures Pictures;
	const auto Taken = Pictures.Add({"# a comment\n00000000000000a1 p/one.webp -10 -40 12 3 0 0\r\nb2 p/one.webp -12 -40 10 3 1 7\n\nc3 p/two.webp 0 0 5 5 0 0\n",
		"7 2 8 16 24 1 -2 3 255 255 255 0 0 -8\n", {}});
	REQUIRE(Taken);
	CHECK(*Taken == 3);
	CHECK(Pictures.FileCount() == 2);
	const auto First = Pictures.Find({0xA1, 0, 1.0f});
	REQUIRE(First);
	CHECK(Pictures.File(First->File) == "p/one.webp");
	CHECK((First->Left == -10 && First->Top == -40 && First->Right == 12 && First->Bottom == 3 && !First->bTurned));
	CHECK(Pictures.Shifts(First->Shifts).empty());
	const auto Second = Pictures.Find({0xB2, 0xA1, 1.0f});
	REQUIRE(Second);
	CHECK((Second->bTurned && Second->File == First->File));
	REQUIRE(Pictures.Shifts(Second->Shifts).size() == 2);
	CHECK(Pictures.Shifts(Second->Shifts)[0].Color == std::array<int16, 3>{8, 16, 24});
	CHECK(Pictures.Shifts(Second->Shifts)[1].By == std::array<int16, 3>{0, 0, -8});
	// Only the frame facing the other way is listed: its picture, turned, on the other side.
	const auto Other = Pictures.Find({0xD4, 0xA1, 1.0f});
	REQUIRE(Other);
	CHECK((Other->Left == -12 && Other->Right == 10 && Other->Top == -40 && Other->bTurned));
	CHECK_FALSE(Pictures.Find({0xD4, 0xD5, 1.0f}));

	// Another pack's shifts have numbers of their own, and what is known stays.
	REQUIRE(Pictures.Add({"a1 p/other.webp 0 0 1 1 0 0\ne5 p/three.webp 0 0 1 1 0 7\n", "7 1 1 2 3 4 5 6\n", {}}));
	CHECK(Pictures.File(Pictures.Find({0xA1, 0, 1.0f})->File) == "p/one.webp");
	CHECK(Pictures.Shifts(Pictures.Find({0xE5, 0, 1.0f})->Shifts).size() == 1);

	CHECK_FALSE(Pictures.Add({"f6 p/one.webp 0 0 1 1 0 9\n", {}, {}}));
	CHECK_FALSE(Pictures.Add({"f6 p/one.webp 0 0 0 1 0 0\n", {}, {}}));
	CHECK_FALSE(Pictures.Add({"f6 p/one.webp 0 0 1\n", {}, {}}));
	CHECK_FALSE(Pictures.Add({{}, "1 2 1 2 3 4 5 6\n", {}}));
}

TEST_CASE("A frame's picture tells which others it is drawn among", "[Graphics]")
{
	FSpriteFramePictures Pictures;
	REQUIRE(Pictures.Add({"a1 p/one.webp 0 0 8 8 0 0 hero\na2 p/one.webp 0 0 8 8 1 0 hero\na3 p/two.webp 0 0 9 9 0 0 hero\na4 p/two.webp 0 0 9 9 0 7 hero\n"
						  "b1 p/other.webp 0 0 8 8 0 0 foe\nc1 p/alone.webp 0 0 8 8 0 0\n",
		"7 1 1 2 3 4 5 6\n", "d1 p/turned.webp 0 0 4 4 hero 1 1 0 0 4 4 0\n"}));
	const auto Files = [&Pictures](uint64 Name)
	{
		std::vector<std::string> Listed;
		for (const FSpriteFramePicture& Picture : Pictures.Group(Pictures.Find({Name, 0, 1.0f})->Group))
		{
			Listed.push_back(Pictures.File(Picture.File));
		}
		return Listed;
	};
	CHECK(Files(0xA2) == std::vector<std::string>{"p/one.webp", "p/two.webp", "p/turned.webp"});
	CHECK(Files(0xA4) == Files(0xA1));
	CHECK(Files(0xB1) == std::vector<std::string>{"p/other.webp"});
	CHECK(Files(0xC1).empty());
	// Another pack's group of that name is another.
	REQUIRE(Pictures.Add({"e1 p/one.webp 0 0 8 8 0 0 hero\n", {}, {}}));
	CHECK(Files(0xE1).size() == 1);
}

TEST_CASE("A frame's picture lies where its parts put it, whichever part places it", "[Graphics]")
{
	const FSpriteFramePicture Picture{0, -10, -40, 14, 3};
	const FSpriteCorners Lies = SpriteFrameCorners(Picture, 8.0f);
	CHECK(Lies == FSpriteCorners{{{-80, -320}, {112, -320}, {-80, 24}, {112, 24}}});
	FSpriteFramePicture Facing = Picture;
	Facing.bTurned = true;
	CHECK(SpriteFrameCorners(Facing, 8.0f) == FSpriteCorners{{{112, -320}, {-80, -320}, {112, 24}, {-80, 24}}});
	FSpriteQuad Turned = Part(-6, -8, 16, 4, 12, 8, true);
	std::swap(Turned.Corners[0], Turned.Corners[2]);
	std::swap(Turned.Corners[1], Turned.Corners[3]);
	for (const FSpriteQuad& Quad : {Part(-4, -20, 0, 0, 8, 12), Part(-6, -8, 16, 4, 12, 8, true), Turned})
	{
		const auto Corners = SharesOfSpritePart(*SpritePartCorners(Quad.Matrix, Quad), Lies);
		REQUIRE(Corners);
		for (std::size_t Corner = 0; Corner < 4; ++Corner)
		{
			const auto At = [&Quad, &Shares = (*Corners)[Corner]](std::size_t Axis)
			{
				const float First = Quad.Corners[0][Axis];
				return First + (Quad.Corners[1][Axis] - First) * Shares[0] + (Quad.Corners[2][Axis] - First) * Shares[1];
			};
			CHECK(std::abs(At(0) - Lies[Corner][0]) < 0.01f);
			CHECK(std::abs(At(1) - Lies[Corner][1]) < 0.01f);
		}
	}
	const FSpriteQuad Empty = Part(0, 0, 0, 0, 0, 8);
	CHECK_FALSE(SharesOfSpritePart(*SpritePartCorners(Empty.Matrix, Empty), Lies));
}

TEST_CASE("A picture's colours move as the frame's own do, by the colours the frame shows near each pixel", "[Graphics]")
{
	// A frame of two pixels: skin at the left that stays, and cloth of almost that colour at the right that turns blue.
	const std::vector<FSpriteColorShift> Shifts{{{123, 98, 74}, {0, 0, 0}}, {{131, 106, 82}, {-99, -74, 98}}};
	const auto Colour = [](uint32 R, uint32 G, uint32 B) { return static_cast<uint16>(R | G << 5 | B << 10); };
	FSpriteFrameColors Frame;
	Frame.Width = 8;
	Frame.Height = 1;
	Frame.Pixels.assign(8, {Colour(15, 12, 9), 0});
	std::fill(Frame.Pixels.begin() + 4, Frame.Pixels.end(), std::array<uint16, 2>{Colour(4, 4, 22), 0});
	REQUIRE(123 == 15 * 255 / 31);
	FImageRgba8 Image{16, 1, {}};
	for (int32 X = 0; X < 16; ++X)
	{
		// Every pixel the same tan, as near one shift's colour as the other's; the last a hole.
		Image.Pixels.insert(Image.Pixels.end(), {127, 102, 78, static_cast<uint8>(X == 15 ? 0 : 255)});
	}
	ShiftSpriteFrameColors(Image, Shifts, Frame);
	CHECK((Image.Pixels[0] == 127 && Image.Pixels[2] == 78 && Image.Pixels[3] == 255));
	const std::size_t Last = 14 * 4;
	CHECK((Image.Pixels[Last] < 40 && Image.Pixels[Last + 2] > 170 && Image.Pixels[Last + 3] == 255));
	CHECK((Image.Pixels[15 * 4] == 127 && Image.Pixels[15 * 4 + 3] == 0));
	FImageRgba8 Same = Image;
	ShiftSpriteFrameColors(Same, {}, Frame);
	CHECK(Same.Pixels == Image.Pixels);
}

TEST_CASE("The colours under a picture are the frame's as the picture is kept", "[Graphics]")
{
	const FVram Vram = Texels();
	const FSpriteQuad Quad = Part(0, 0, 0, 0, 4, 2);
	const std::vector<const FSpriteQuad*> Parts{&Quad};
	FSpriteFramePicture Picture;
	Picture.Right = 5;
	Picture.Bottom = 2;
	const FSpriteFrameColors Shown = SpriteFrameColorsUnder(Vram, Parts, Picture);
	REQUIRE((Shown.Width == 5 && Shown.Height == 2));
	CHECK((Shown.Pixels[0][0] == 1 && Shown.Pixels[2][0] == 3 && Shown.Pixels[3][0] == 0 && Shown.Pixels[4][0] == 0));
	CHECK(Shown.Pixels[5][0] == 33);
	Picture.bTurned = true;
	const FSpriteFrameColors Turned = SpriteFrameColorsUnder(Vram, Parts, Picture);
	CHECK((Turned.Pixels[4][0] == 1 && Turned.Pixels[2][0] == 3 && Turned.Pixels[0][0] == 0));
}
