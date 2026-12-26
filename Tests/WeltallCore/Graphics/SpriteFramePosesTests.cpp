#include "Graphics/SpriteFramePoses.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <vector>

using namespace Weltall;

namespace
{
	constexpr int32 PageX = 320;
	constexpr float Unit = 8.0f;

	uint16 TexelAt(int32 U, int32 V) { return static_cast<uint16>(1 + U + 32 * V); }

	FVram Texels()
	{
		FVram Vram;
		FVramImage Image{{PageX, 0, 64, 32}, {}};
		for (int32 V = 0; V < 32; ++V)
		{
			for (int32 U = 0; U < 64; ++U)
			{
				Image.Units.push_back(TexelAt(U, V));
			}
		}
		Vram.Upload(Image);
		return Vram;
	}

	/** A rectangle of a direct page's texels, and where a frame draws it, in its own pixels. */
	struct FPiece
	{
		int32 U = 0;
		int32 V = 0;
		int32 Width = 0;
		int32 Height = 0;
		int32 X = 0;
		int32 Y = 0;
	};

	uint64 Hashed(uint64 Value, int32 Bytes, uint64 Hash)
	{
		for (int32 Byte = 0; Byte < Bytes; ++Byte)
		{
			Hash = (Hash ^ (Value >> 8 * Byte & 0xFF)) * 1099511628211ull;
		}
		return Hash;
	}

	constexpr uint64 HashStart = 14695981039346656037ull;

	/** The digest a pack has for the piece's texels, and which way of the four gives it. */
	std::pair<uint64, uint8> Digest(const FPiece& Piece)
	{
		std::pair<uint64, uint8> Least{~0ull, 0};
		for (uint8 Way = 0; Way < 4; ++Way)
		{
			uint64 Hash = Hashed(static_cast<uint32>(Piece.Height), 4, Hashed(static_cast<uint32>(Piece.Width), 4, HashStart));
			for (int32 Row = 0; Row < Piece.Height; ++Row)
			{
				for (int32 Column = 0; Column < Piece.Width; ++Column)
				{
					const uint16 Colour = TexelAt(Piece.U + ((Way & 1) != 0 ? Piece.Width - 1 - Column : Column), Piece.V + ((Way & 2) != 0 ? Piece.Height - 1 - Row : Row));
					for (int32 Channel = 0; Channel < 3; ++Channel)
					{
						Hash = Hashed(static_cast<uint64>((Colour >> 5 * Channel & 31) * 255 / 31), 1, Hash);
					}
					Hash = Hashed(255, 1, Hash);
				}
			}
			Least = std::min(Least, {Hash, Way});
		}
		return Least;
	}

	const std::vector<FPiece> Body{{0, 0, 8, 12, -4, -30}, {16, 0, 12, 10, -6, -18}, {32, 0, 6, 8, 0, -8}};

	/** The pieces' digest together. */
	uint64 DigestOf(const std::vector<FPiece>& Pieces)
	{
		std::vector<uint64> Digests;
		for (const FPiece& Piece : Pieces)
		{
			Digests.push_back(Digest(Piece).first);
		}
		std::ranges::sort(Digests);
		uint64 Hash = Hashed(Digests.size(), 4, HashStart);
		for (const uint64 Each : Digests)
		{
			Hash = Hashed(Each, 8, Hash);
		}
		return Hash;
	}

	/** The frame that draws the pieces upright, its picture a pixel larger than they are on every side. */
	FSpriteFramePose Upright(const std::vector<FPiece>& Pieces, uint32 File)
	{
		FSpriteFramePose Pose;
		Pose.Picture = {File, -7, -31, 7, 1};
		for (const FPiece& Piece : Pieces)
		{
			const auto [Shown, Way] = Digest(Piece);
			Pose.Parts.push_back({Shown, Way, {static_cast<int16>(Piece.X), static_cast<int16>(Piece.Y), static_cast<int16>(Piece.X + Piece.Width), static_cast<int16>(Piece.Y + Piece.Height)}, {}});
		}
		return Pose;
	}

	/** The pieces as a sprite's parts, each taken from its place by Move(its number, pixel) and put into units. */
	template <typename TMove>
	std::vector<FSpriteQuad> Drawn(const std::vector<FPiece>& Pieces, TMove&& Move)
	{
		std::vector<FSpriteQuad> Quads;
		for (std::size_t Number = 0; Number < Pieces.size(); ++Number)
		{
			const FPiece& Piece = Pieces[Number];
			FSpriteQuad& Quad = Quads.emplace_back();
			Quad.Matrix = FGteMatrix::Identity();
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				const std::array<float, 2> At = Move(Number, std::array<float, 2>{static_cast<float>(Piece.X + ((Corner & 1) != 0 ? Piece.Width : 0)),
					static_cast<float>(Piece.Y + ((Corner & 2) != 0 ? Piece.Height : 0))});
				Quad.Corners[Corner] = {static_cast<int16>(std::lround(At[0] * Unit)), static_cast<int16>(std::lround(At[1] * Unit)), 0};
			}
			Quad.U0 = static_cast<int16>(Piece.U);
			Quad.U1 = static_cast<int16>(Piece.U + Piece.Width);
			Quad.V0 = static_cast<int16>(Piece.V);
			Quad.V1 = static_cast<int16>(Piece.V + Piece.Height);
			Quad.TexturePage = PageX / 64 | 2 << 7;
		}
		return Quads;
	}

	std::optional<FSpriteFramePoses::FFound> Find(const FSpriteFramePoses& Poses, const std::vector<FSpriteQuad>& Quads)
	{
		std::vector<const FSpriteQuad*> Parts;
		for (const FSpriteQuad& Quad : Quads)
		{
			Parts.push_back(&Quad);
		}
		return Poses.Find(Texels(), Parts);
	}

	bool IsNear(const std::array<float, 2>& Place, float X, float Y)
	{
		return std::hypot(Place[0] - X * Unit, Place[1] - Y * Unit) < 0.2f * Unit;
	}

	using FPixel = std::array<float, 2>;
}

TEST_CASE("A sprite moved, mirrored or turned as one is found by its parts and drawn whole", "[Graphics]")
{
	FSpriteFramePoses Poses;
	Poses.Add(DigestOf(Body), Upright(Body, 3));
	CHECK(Poses.Num() == 1);

	const auto Moved = Find(Poses, Drawn(Body, [](std::size_t, FPixel At) { return FPixel{At[0] + 5, At[1] - 2}; }));
	REQUIRE(Moved);
	CHECK((Moved->Picture.File == 3 && Moved->Cuts.empty()));
	CHECK((IsNear(Moved->Corners[0], -2, -33) && IsNear(Moved->Corners[1], 12, -33) && IsNear(Moved->Corners[2], -2, -1)));

	const auto Mirrored = Find(Poses, Drawn(Body, [](std::size_t, FPixel At) { return FPixel{-At[0], At[1]}; }));
	REQUIRE(Mirrored);
	CHECK((IsNear(Mirrored->Corners[0], 7, -31) && IsNear(Mirrored->Corners[1], -7, -31) && IsNear(Mirrored->Corners[3], -7, 1)));

	// Lying on its back, and one of its parts with it by a matrix of its own.
	std::vector<FSpriteQuad> Lying = Drawn(Body, [](std::size_t Number, FPixel At) { return Number == 2 ? At : FPixel{-At[1], At[0]}; });
	Lying[2].Matrix.M = {{{0, -FGteMatrix::One, 0}, {FGteMatrix::One, 0, 0}, {0, 0, FGteMatrix::One}}};
	const auto Turned = Find(Poses, Lying);
	REQUIRE(Turned);
	CHECK((Turned->Cuts.empty() && IsNear(Turned->Corners[0], 31, -7) && IsNear(Turned->Corners[1], 31, 7) && IsNear(Turned->Corners[2], -1, -7)));

	// Other parts, one part too few, or none.
	CHECK_FALSE(Find(Poses, Drawn({Body[0], Body[1]}, [](std::size_t, FPixel At) { return At; })));
	CHECK_FALSE(Find(Poses, Drawn({Body[0], Body[1], {33, 0, 6, 8, 0, -8}}, [](std::size_t, FPixel At) { return At; })));
	CHECK_FALSE(Find(Poses, {}));
}

TEST_CASE("A frame most of whose parts lie together is drawn whole by them, one that has come apart in pieces", "[Graphics]")
{
	FSpriteFramePoses Poses;
	Poses.Add(DigestOf(Body), Upright(Body, 3));
	const auto Kicking = Find(Poses, Drawn(Body, [](std::size_t Number, FPixel At) { return Number == 2 ? FPixel{At[1] + 20, At[0]} : FPixel{At[0], At[1] + 4}; }));
	REQUIRE(Kicking);
	CHECK((Kicking->Cuts.empty() && IsNear(Kicking->Corners[0], -7, -27) && IsNear(Kicking->Corners[3], 7, 5)));

	std::vector<FSpriteQuad> Scattered = Drawn(Body, [](std::size_t Number, FPixel At) { return FPixel{At[0] + 9.0f * static_cast<float>(Number), At[1]}; });
	// One shows its texels turned across, as the picture has not.
	std::swap(Scattered[1].U0, Scattered[1].U1);
	const auto Apart = Find(Poses, Scattered);
	REQUIRE(Apart);
	REQUIRE(Apart->Cuts.size() == 3);
	CHECK(Apart->Cuts[0] == FSpriteCorners{{{3, 1}, {11, 1}, {3, 13}, {11, 13}}});
	CHECK(Apart->Cuts[1] == FSpriteCorners{{{13, 13}, {1, 13}, {13, 23}, {1, 23}}});
}

TEST_CASE("Of the frames with the same parts, the one they lie most alike is drawn, a turned one by its parts' middles", "[Graphics]")
{
	const auto Fallen = [](std::size_t Number, FPixel At) { return Number == 0 ? FPixel{-At[1] - 20, At[0] - 10} : At; };
	const std::vector<FSpriteQuad> Falling = Drawn(Body, Fallen);
	std::vector<FPiece> Bent = Body;
	Bent[0].X += 6;
	FSpriteFramePose Turned = Upright(Body, 5);
	Turned.bDrawnTurned = true;
	for (std::size_t Number = 0; Number < Body.size(); ++Number)
	{
		const FPiece& Piece = Body[Number];
		Turned.Parts[Number].Middle = Fallen(Number, {static_cast<float>(Piece.X) + static_cast<float>(Piece.Width) / 2.0f, static_cast<float>(Piece.Y) + static_cast<float>(Piece.Height) / 2.0f});
	}
	FSpriteFramePoses Poses;
	Poses.Add(DigestOf(Body), Upright(Body, 3));
	Poses.Add(DigestOf(Body), Upright(Bent, 4));
	Poses.Add(DigestOf(Body), Turned);
	const auto FileOf = [&Poses](const std::vector<FSpriteQuad>& Quads) { return Find(Poses, Quads).value_or(FSpriteFramePoses::FFound{}).Picture.File; };
	const auto Still = [](std::size_t, FPixel At) { return At; };
	CHECK(FileOf(Drawn(Body, Still)) == 3);
	CHECK(FileOf(Drawn(Bent, Still)) == 4);
	CHECK(FileOf(Falling) == 5);
	const auto Found = Find(Poses, Falling);
	REQUIRE(Found);
	CHECK((IsNear(Found->Corners[0], -7, -31) && IsNear(Found->Corners[3], 7, 1)));
}
