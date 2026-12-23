#include "Field/FieldMap.h"
#include "Field/FieldScene.h"
#include "Graphics/SurfacePictures.h"
#include "Graphics/TextureRegion.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Weltall;

// Xenogears HD's list of map 3's floors and walls: its first parts, and the page the first one's polygons are drawn from.
TEST_CASE("A field's parts have the names the HD packs' surfaces go by", "[Field][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	const auto Map = LoadFieldMap(Disc->Image(), *Index, 3);
	REQUIRE(Map);
	const auto Scene = BuildFieldScene(*Map);
	REQUIRE(Scene);
	int32 Found = 0;
	for (const FFieldScenePolygon& Polygon : Scene->Polygons)
	{
		const uint64 Shape = FieldSurfacePart(Scene->PartOf(Scene->Objects[Polygon.Object])).Shape;
		if (Shape == 0x349AFE25B5ECDD22ull && Polygon.Primitive <= 8)
		{
			CHECK(PackTextureView(Polygon.Page, Polygon.Clut) == 0x7A8036);
			++Found;
		}
		Found += Shape == 0x3E40FAF0EDA249E7ull && Polygon.Primitive == 0 ? 100 : 0;
	}
	CHECK(Found == 109);
}
