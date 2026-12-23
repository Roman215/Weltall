#include "Display/DisplayDevice.h"
#include "Field/FieldFrame.h"
#include "Field/FieldSceneFrame.h"
#include "Graphics/SurfacePictures.h"
#include "Graphics/Vram.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OffscreenRender.h"
#include "PixelFormat.h"
#include "RenderingThread.h"
#include "Rendering/FieldSceneRendering.h"
#include "Rendering/TextureMods.h"
#include "Rendering/VramTexture.h"
#include "Scene/FieldSurfaces.h"
#include "Scene/WorldMapFrameDraw.h"
#include "WorldMap/WorldMapFrame.h"

#if WITH_DEV_AUTOMATION_TESTS

// What an HD pack draws whole: the scenery's surfaces and the world map's ground, from pictures kept as BC7 blocks.

namespace
{
	/** An HD pack's own kind of picture, Across x Down blocks, each of one opaque colour (of 7 bits a channel). */
	TArray<uint8> PackPicture(int32 Across, int32 Down, TFunctionRef<FColor(int32, int32)> BlockColor)
	{
		TArray<uint8> File;
		const auto Put = [&File](uint64 Value, int32 Bytes) { for (int32 Byte = 0; Byte < Bytes; ++Byte) File.Add(static_cast<uint8>(Value >> (8 * Byte))); };
		for (const uint32 Value : {0x37434258u, 1u, static_cast<uint32>(Across * 4), static_cast<uint32>(Down * 4), 1u, 0u, static_cast<uint32>(Across * Down * 16), 0u}) Put(Value, 4);
		for (int32 Y = 0; Y < Down; ++Y)
		{
			for (int32 X = 0; X < Across; ++X)
			{
				// Mode 5: each channel's two ends of 7 bits from bit 8 on, alike.
				const FColor Color = BlockColor(X, Y);
				uint64 Block = 1ull << 5;
				int32 At = 8;
				for (const uint8 Channel : {Color.R, Color.G, Color.B})
				{
					const uint64 End = Channel >> 1;
					Block |= End << At | End << (At + 7);
					At += 14;
				}
				Put(Block, 8);
				Put(0, 8);
			}
		}
		return File;
	}

	bool SaveText(const FString& File, const FString& Text) { return FFileHelper::SaveStringToFile(Text, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); }

	bool IsNearly(const FColor& Pixel, const FColor& Color)
	{
		return FMath::Abs(Pixel.R - Color.R) <= 3 && FMath::Abs(Pixel.G - Color.G) <= 3 && FMath::Abs(Pixel.B - Color.B) <= 3;
	}

	/** The folder a test's pack lies in, gone after it. */
	struct FPackFolder
	{
		explicit FPackFolder(const TCHAR* Name) : Path(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation") / Name))
		{
			IFileManager::Get().DeleteDirectory(*Path, false, true);
			IFileManager::Get().MakeDirectory(*Path, true);
		}
		~FPackFolder()
		{
			TextureMods().Configure({std::filesystem::path(*Path), false, false});
			IFileManager::Get().DeleteDirectory(*Path, false, true);
		}
		FString Path;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTexturePackFieldSurfacesTest, "Weltall.Rendering.PacksDrawTheFieldsSurfacesWhole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTexturePackFieldSurfacesTest::RunTest(const FString&)
{
	if (!GPixelFormats[PF_BC7].Supported)
	{
		AddInfo(TEXT("This GPU does not read BC7: packs' surfaces are not drawn."));
		return true;
	}
	// Two quads side by side, 100 pixels a side, a white texel each: a floor of a part drawn 1000 units ahead with H = 500.
	Weltall::FVram Vram;
	Vram.Upload({{0, 0, 4, 1}, std::vector<Weltall::uint16>(4, 0x1111)});
	Vram.Upload({{0, 256, 4, 1}, {0x0000, 0x7FFF, 0x7FFF, 0x7FFF}});
	Weltall::FFieldScene Scene;
	Weltall::FMdlPart& Part = Scene.Models.emplace_back().Parts.emplace_back();
	Part.Vertices = {{-200, -100, 0}, {0, -100, 0}, {200, -100, 0}, {-200, 100, 0}, {0, 100, 0}, {200, 100, 0}};
	for (uint16 Quad = 0; Quad < 2; ++Quad)
	{
		Weltall::FMdlPrimitive& Primitive = Part.Primitives.emplace_back();
		Primitive.Type = Weltall::EMdlPrimitiveType::StaticTexturedQuad;
		Primitive.Code = 0x2C;
		Primitive.Color = {128, 128, 128};
		Primitive.Vertices = {Quad, static_cast<uint16>(Quad + 1), static_cast<uint16>(Quad + 3), static_cast<uint16>(Quad + 4)};
		Primitive.Uvs = {Weltall::FMdlUv{0, 0}, Weltall::FMdlUv{15, 0}, Weltall::FMdlUv{0, 0}, Weltall::FMdlUv{15, 0}};
		Weltall::FFieldScenePolygon& Polygon = Scene.Polygons.emplace_back();
		Polygon.Primitive = Quad;
		Polygon.Packet.Code = Primitive.Code;
		Polygon.Packet.Colors[0] = Primitive.Color;
		Polygon.Clut = Weltall::FClutPosition::FromAttribute(256 << 6);
	}
	Weltall::FFieldSceneObject& Object = Scene.Objects.emplace_back();
	Object.Placement = Weltall::FGteMatrix::Identity();
	Object.Bounds = {{0, 0, 0}, 5000};
	Object.PolygonCount = 2;
	Weltall::FFieldFrame Frame;
	Frame.View.View = Weltall::FGteMatrix::Identity();
	Frame.View.View.T = {0, 0, 1000};
	Frame.View.Scene = Frame.View.View;
	Frame.View.ScreenRotation = Weltall::FGteMatrix::Identity();
	Frame.View.Billboard = Weltall::FGteMatrix::Identity();
	Frame.View.ProjectionDistance = 500;
	Frame.bSceneDrawn = true;
	Weltall::EvaluateFieldScene(Scene, Frame.View, Weltall::EFieldCulling::InRange, Frame.Scenery);
	Frame.SceneryWorld.assign(1, {});
	for (const uint32 Polygon : Frame.Scenery.DrawOrder) Frame.Order.push_back({Polygon, Weltall::EFieldDrawKind::Scenery});

	// A pack's picture of the whole floor, both quads, a pixel two units: its left half red but for a blue last quarter below,
	// its right half green.
	const FPackFolder Pack(TEXT("TexturePackSurfaces"));
	const FString Index = FString::Printf(TEXT("%016llx -1 0 p/floor.bc7 0 1 -200 -100 0.5 200 100 0,1\n"),
		static_cast<unsigned long long>(Weltall::FieldSurfacePart(Part).Shape));
	const TArray<uint8> Floor = PackPicture(50, 25, [](int32 X, int32 Y) { return X >= 25 ? FColor(0, 254, 0) : Y >= 19 ? FColor(0, 0, 254) : FColor(254, 0, 0); });
	if (!TestTrue(TEXT("The pack is saved"), SaveText(Pack.Path / TEXT("hd/xhd_ground/map1/index.txt"), Index) &&
		FFileHelper::SaveArrayToFile(Floor, *(Pack.Path / TEXT("hd/xhd_ground/map1/p/floor.bc7"))))) return false;

	FVramTexture Units;
	BeginInitResource(&Units);
	Weltall::FFieldSurfaces Surfaces;
	const auto Draw = [&](int32 Scale)
	{
		FFieldSceneMesh Mesh(Scene);
		Mesh.DrawSurfaces(Scene, Surfaces);
		FFieldRenderOptions Options;
		Weltall::FFieldSceneDraw Built;
		Weltall::BuildFieldFrameDraw(Scene, Frame, nullptr, 1.0f, Mesh, Options, Built);
		Units.FollowPictures(Vram, {.Mesh = &Mesh, .Scenes = {&Built}});
		return RenderFieldSceneOffscreen(Mesh, Units, Built, FIntPoint(320, 224) * Scale);
	};
	Units.Follow(Vram);
	double Now = 0.0;
	const auto Follow = [&](bool bNewScene) { return Surfaces.Follow(&TextureMods(), Scene, bNewScene, Vram, Now += 1.0); };
	TestFalse(TEXT("Without a pack the mesh stays as it is"), Follow(true));
	const TArray<FColor> Without = Draw(1);
	TextureMods().Configure({std::filesystem::path(*Pack.Path), true, false});
	TestFalse(TEXT("The picture is only being read"), Follow(false));
	TextureMods().FinishDecodes();
	TestTrue(TEXT("Once read, the mesh is to be made with it"), Follow(false));
	TestFalse(TEXT("And then stays"), Follow(false));
	TestEqual(TEXT("Both quads draw it"), static_cast<int32>(Surfaces.Polygons().size()), 2);
	TestEqual(TEXT("It is one picture"), static_cast<int32>(Surfaces.Pictures().size()), 1);
	const TArray<FColor> Whole = Draw(1);
	const TArray<FColor> Double = Draw(2);
	TextureMods().Configure({std::filesystem::path(*Pack.Path), false, false});
	TestTrue(TEXT("With the pack away the mesh is to be made again"), Follow(false));
	const TArray<FColor> After = Draw(1);
	BeginReleaseResource(&Units);
	FlushRenderingCommands();
	if (!TestTrue(TEXT("The frames were read back"), Without.Num() == 320 * 224 && Whole.Num() == 320 * 224 && Double.Num() == 640 * 448 && After.Num() == 320 * 224)) return false;
	const auto At = [](const TArray<FColor>& Pixels, int32 X, int32 Y, int32 Scale = 1) { return Pixels[Y * Scale * 320 * Scale + X * Scale]; };
	TestTrue(TEXT("The original's texel without the pack"), IsNearly(At(Without, 80, 80), FColor::White) && IsNearly(At(After, 80, 80), FColor::White));
	for (const int32 Scale : {1, 2})
	{
		const TArray<FColor>& Pixels = Scale == 1 ? Whole : Double;
		TestTrue(TEXT("The picture's left half on the first quad"), IsNearly(At(Pixels, 70, 70, Scale), FColor(255, 0, 0)));
		TestTrue(TEXT("Its lower part below"), IsNearly(At(Pixels, 70, 155, Scale), FColor(0, 0, 255)));
		TestTrue(TEXT("Its right half on the second"), IsNearly(At(Pixels, 200, 120, Scale), FColor(0, 255, 0)));
		TestTrue(TEXT("Nothing beside the floor"), IsNearly(At(Pixels, 40, 112, Scale), FColor::Black));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTexturePackWorldGroundTest, "Weltall.Rendering.PacksDrawTheWorldMapsGroundWhole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTexturePackWorldGroundTest::RunTest(const FString&)
{
	if (!GPixelFormats[PF_BC7].Supported)
	{
		AddInfo(TEXT("This GPU does not read BC7: packs' ground is not drawn."));
		return true;
	}
	Weltall::FVram Vram;
	Vram.Upload({{0, 0, 4, 1}, std::vector<Weltall::uint16>(4, 0x1111)});
	Vram.Upload({{0, 256, 4, 1}, {0x0000, 0x7FFF, 0x7FFF, 0x7FFF}});
	// A world of one block, its first two cells drawn 100 pixels a side; the pack's picture red but for its second column of
	// cells, green, and the cell south of the first moves.
	const FPackFolder Pack(TEXT("TexturePackGround"));
	constexpr uint64 Name = 0x1122334455667788;
	const FString Cells = TEXT("00000001") + FString::ChrN(56, TEXT('0'));
	const TArray<uint8> Block = PackPicture(16, 16, [](int32 X, int32) { return X == 1 ? FColor(0, 200, 0) : FColor(200, 0, 0); });
	if (!TestTrue(TEXT("The pack is saved"), SaveText(Pack.Path / TEXT("hd/xhd_world/1122334455667788/index.txt"), TEXT("0 0 other/block.png ") + Cells + TEXT(" key\n")) &&
		FFileHelper::SaveArrayToFile(Block, *(Pack.Path / TEXT("hd/xhd_world/other/block.bc7"))))) return false;

	Weltall::FWorldMapFrame Frame;
	Frame.ScreenCenterX = 160;
	Frame.ScreenCenterY = 108;
	Frame.ProjectionDistance = 256;
	Frame.FogColor = {0, 0, 240};
	const auto AddCell = [&Frame](int32 X, int32 Y, uint8 Column, uint8 Row, uint8 FogLevel)
	{
		Weltall::FWorldMapPolygon& Polygon = Frame.Polygons.emplace_back();
		Polygon.Layer = Weltall::EWorldMapLayer::Terrain;
		Polygon.bTextured = true;
		Polygon.Clut = 256 << 6;
		Polygon.TexelMax = {15, 0};
		Polygon.GroundBlock = 0;
		Polygon.FogLevel = FogLevel;
		for (std::size_t Corner = 0; Corner < 3; ++Corner)
		{
			const int32 Across = Corner == 1 ? 1 : 0;
			const int32 Down = Corner == 2 ? 1 : 0;
			Polygon.View[Corner] = {static_cast<float>(X + Across * 100 - 160) * 4.0f, static_cast<float>(Y + Down * 100 - 108) * 4.0f, 1024.0f};
			Polygon.GroundPlaces[Corner] = {static_cast<uint8>(Column + Across), static_cast<uint8>(Row + Down)};
		}
	};
	AddCell(0, 0, 0, 0, 0);
	AddCell(100, 0, 1, 0, 0);
	AddCell(200, 0, 0, 0, 16);
	AddCell(0, 100, 0, 1, 0);

	FVramTexture Units;
	BeginInitResource(&Units);
	const auto Draw = [&](const Weltall::FWorldMapGroundPictures* Ground)
	{
		const FFieldSceneMesh NoMesh{Weltall::FFieldScene{}};
		Weltall::FWorldMapRenderOptions Options;
		Weltall::FFieldSceneDraw Built;
		Weltall::BuildWorldMapFrameDraw(Frame, nullptr, Options, Built, 216.0f, 1.0f, nullptr, nullptr, &TextureMods(), &Vram, Ground);
		Units.FollowPictures(Vram, {.Scenes = {&Built}});
		return RenderFieldSceneOffscreen(NoMesh, Units, Built, FIntPoint(320, 216));
	};
	Units.Follow(Vram);
	TextureMods().Configure({std::filesystem::path(*Pack.Path), true, false});
	TestNull(TEXT("Another ground has no pictures"), TextureMods().FindWorldGround(Name + 1, 1, 1));
	const Weltall::FWorldMapGroundPictures* Ground = TextureMods().FindWorldGround(Name, 1, 1);
	if (!TestNotNull(TEXT("The ground's pictures are found by its name"), Ground)) return false;
	const TArray<FColor> Waiting = Draw(Ground);
	TextureMods().FinishDecodes();
	const TArray<FColor> Whole = Draw(Ground);
	BeginReleaseResource(&Units);
	FlushRenderingCommands();
	if (!TestTrue(TEXT("The frames were read back"), Waiting.Num() == 320 * 216 && Whole.Num() == 320 * 216)) return false;
	const auto At = [](const TArray<FColor>& Pixels, int32 X, int32 Y) { return Pixels[Y * 320 + X]; };
	TestTrue(TEXT("While it is read, the tiles are drawn"), IsNearly(At(Waiting, 20, 20), FColor::White));
	TestTrue(TEXT("The first cell from the block's picture"), IsNearly(At(Whole, 20, 20), FColor(200, 0, 0)));
	TestTrue(TEXT("The second cell from its own part of it"), IsNearly(At(Whole, 120, 20), FColor(0, 200, 0)));
	TestTrue(TEXT("Half fogged halfway to the fog's colour"), IsNearly(At(Whole, 220, 20), FColor(100, 0, 120)));
	TestTrue(TEXT("A moving cell from its tile"), IsNearly(At(Whole, 20, 120), FColor::White));
	return true;
}

#endif
