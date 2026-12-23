#include "Graphics/MdlModel.h"
#include "Graphics/SurfacePictures.h"

#include <catch_amalgamated.hpp>

#include <string>

using namespace Weltall;

namespace
{
	FMdlPart Quad()
	{
		FMdlPart Part;
		Part.Vertices = {{-100, 0, -50}, {100, 0, -50}, {-100, 0, 50}, {100, 0, 50}};
		FMdlPrimitive Primitive;
		Primitive.Type = EMdlPrimitiveType::TexturedQuad;
		Primitive.Vertices = {0, 1, 2, 3};
		Primitive.Uvs = {{{0, 0}, {31, 0}, {0, 15}, {31, 15}}};
		Part.Primitives = {Primitive};
		return Part;
	}

	const auto NoState = [](uint32) { return uint32{0}; };
}

TEST_CASE("A model's part is named by its shape, a field's by its texels too", "[Graphics]")
{
	const FMdlPart Part = Quad();
	const FSurfacePart Field = FieldSurfacePart(Part);
	CHECK((Field.Slot == -1 && Field.Bone == 0));
	CHECK(FieldSurfacePart(Quad()) == Field);
	FMdlPart Other = Quad();
	Other.Primitives[0].Uvs[3].V = 16;
	CHECK(FieldSurfacePart(Other) != Field);
	CHECK(BattleSurfacePart(Other, 31, 2) == BattleSurfacePart(Part, 31, 2));
	CHECK(BattleSurfacePart(Part, 31, 2) != BattleSurfacePart(Part, 31, 3));
	CHECK(BattleSurfacePart(Part, 31, 2) != BattleSurfacePart(Part, 3, 2));
	Other.Vertices[1][1] = -1;
	CHECK(BattleSurfacePart(Other, 31, 2).Shape != BattleSurfacePart(Part, 31, 2).Shape);
	// The digest of no bytes, and of the byte 'a' twice over: FNV-1a's own.
	CHECK(BattleSurfacePart({}, 0, 0).Shape == 0xCBF29CE484222325ull);
}

TEST_CASE("A page's state tells its pictures and their places apart", "[Graphics]")
{
	FBeetleTexturePart Part;
	Part.Width = 64;
	Part.Height = 256;
	const uint32 One = AddPagePicture(0, {0x1234, 0x5678}, Part);
	CHECK((One & 1) == 1);
	CHECK(AddPagePicture(0, {0x1234, 0x5679}, Part) != One);
	CHECK(AddPagePicture(One, {0x1234, 0x5678}, Part) != One);
	Part.U = 64;
	CHECK(AddPagePicture(0, {0x1234, 0x5678}, Part) != One);
	// A whole page's height is kept in eight bits.
	Part.Height = 0;
	Part.U = 0;
	CHECK(AddPagePicture(0, {0x1234, 0x5678}, Part) == One);
}

TEST_CASE("A part's polygons are drawn from the picture listed for them", "[Graphics]")
{
	FSurfacePictures Surfaces;
	const auto Added = Surfaces.Add("# a comment\n"
									"00000000000000a1 31 4 sheet_0.bc7 0 2 -100.5 -50 2 400 200 0,1,7\n"
									"a1 31 4 sheet_1.bc7 2 1 0 12.25 0.5 64 32 2\r\n"
									"a1 31 5 sheet_0.bc7 0 1 0 0 1 400 200 0\n");
	REQUIRE(Added);
	CHECK(*Added == 3);
	CHECK(Surfaces.Num() == 3);
	REQUIRE(Surfaces.FileCount() == 2);
	CHECK(Surfaces.FindPart({0xA1, 31, 6}) == nullptr);
	const FSurfacePictures::FPart* Part = Surfaces.FindPart({0xA1, 31, 4});
	REQUIRE(Part != nullptr);
	CHECK((Part->Has(1) && Part->Has(2) && !Part->Has(3)));
	const FSurfacePicture* Floor = Surfaces.Find(*Part, 7, 0, NoState);
	REQUIRE(Floor != nullptr);
	CHECK(Surfaces.File(Floor->File) == "sheet_0.bc7");
	CHECK(Floor == Surfaces.Find(*Part, 0, 5, NoState));
	CHECK(Floor->Place({-100, 3, 50}) == std::array<float, 2>{0.0025f, 1.0f});
	const FSurfacePicture* Wall = Surfaces.Find(*Part, 2, 0, NoState);
	REQUIRE(Wall != nullptr);
	CHECK(Surfaces.File(Wall->File) == "sheet_1.bc7");
	CHECK(Wall->Place({9, 12, 64}) == std::array<float, 2>{0.5f, -0.00390625f});
	CHECK(Surfaces.Find(*Part, 3, 0, NoState) == nullptr);
}

TEST_CASE("A polygon's picture is drawn only from a page in the state it was made from", "[Graphics]")
{
	constexpr uint32 View = 0x7A8036;
	const FSurfacePart Part{0xB2};
	FSurfacePictures Surfaces;
	REQUIRE(Surfaces.Add("b2 -1 0 day.bc7 0 2 0 0 1 8 8 0,1 007a8036-0000000f,7a8037-1 0,1\n"));
	// By night, another map's index; and the same again, which is left out.
	REQUIRE(Surfaces.Add("b2 -1 0 night.bc7 0 2 0 0 1 8 8 0,1 007a8036-000000ff,7a8037-1 0,1\n"));
	const auto Again = Surfaces.Add("b2 -1 0 again.bc7 0 2 0 0 1 8 8 0,1 007a8036-000000ff,7a8037-1 0,1\n");
	REQUIRE(Again);
	CHECK(*Again == 0);
	const auto FileAt = [&](uint32 State, uint32 Seen)
	{
		const FSurfacePicture* Found = Surfaces.Find(*Surfaces.FindPart(Part), 0, Seen, [State](uint32) { return State; });
		return Found != nullptr ? Surfaces.File(Found->File) : std::string();
	};
	CHECK(FileAt(0xF, View) == "day.bc7");
	CHECK(FileAt(0xFF, View) == "night.bc7");
	CHECK(FileAt(0xFFF, View).empty());
	CHECK(FileAt(0xF, View + 1).empty());
	// One without pages stands alone.
	const auto Pageless = Surfaces.Add("b2 -1 0 any.bc7 0 2 0 0 1 8 8 0\nc3 -1 0 any.bc7 0 2 0 0 1 8 8 0\n");
	REQUIRE(Pageless);
	CHECK(*Pageless == 1);
}

TEST_CASE("A wrong line of a surfaces' index is named", "[Graphics]")
{
	for (const char* Line : {"zz -1 0 a.bc7 0 2 0 0 1 8 8 0", "b2 -1 0 a.bc7 0 3 0 0 1 8 8 0", "b2 -1 0 a.bc7 0 2 0 0 0 8 8 0", "b2 -1 0 a.bc7 0 2 0 0 1 8 0 0",
			 "b2 -1 0 a.bc7 0 2 0 0 1 8 8", "b2 -1 0 a.bc7 0 2 0 0 1 8 8 0,x", "b2 -1 0 a.bc7 0 2 0 0 1 8 8 0 12 0", "b2 -1 0 a.bc7 0 2 0 0 1 8 8 0 1-2 1",
			 "b2 -1 0 a.bc7 0 2 0 1e5 1 8 8 0"})
	{
		CAPTURE(Line);
		FSurfacePictures Surfaces;
		const auto Added = Surfaces.Add("# first\n" + std::string(Line) + "\n");
		REQUIRE_FALSE(Added);
		CHECK(Added.Error().Message.find("line 2") != std::string::npos);
	}
}
