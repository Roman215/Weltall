#include "Display/WorldMapDisplay.h"

#include "Display/DisplayDevice.h"
#include "Field/FieldScene.h"
#include "Game/WorldMapProgram.h"
#include "Presentation/DrawList.h"
#include "Scene/ScenePictures.h"

#include <algorithm>

namespace Weltall
{
	FWorldMapRenderOptions WorldMapOptionsOf(const FFieldRenderOptions& Field)
	{
		FWorldMapRenderOptions Options;
		Options.Sorting = Field.Sorting;
		Options.Filter = Field.Filter;
		Options.SpriteFilter = Field.SpriteFilter;
		Options.AntiAliasing = Field.AntiAliasing;
		return Options;
	}

	FWorldMapDisplay::FWorldMapDisplay(IDisplayDevice& InDevice)
		: Device(InDevice), Vram(InDevice.MakeVram()), NoMesh(InDevice.MakeSceneMesh(FFieldSceneMesh(FFieldScene{})))
	{
	}

	FWorldMapDisplay::~FWorldMapDisplay() = default;

	void FWorldMapDisplay::Gather(const FWorldMapFrame& LatestFrame, const FWorldMapFrame* PreviousFrame, std::initializer_list<FDrawList FWorldMapFrame::*> From,
		FLayer& Layer)
	{
		const auto Into = [From](const FWorldMapFrame& Frame, FDrawList& List)
		{
			List.Primitives.clear();
			for (FDrawList FWorldMapFrame::* Part : From)
			{
				const std::vector<FDrawPrimitive>& Primitives = (Frame.*Part).Primitives;
				List.Primitives.insert(List.Primitives.end(), Primitives.begin(), Primitives.end());
			}
		};
		Into(LatestFrame, Layer.Latest);
		Layer.bPrevious = PreviousFrame != nullptr;
		if (Layer.bPrevious)
		{
			Into(*PreviousFrame, Layer.Previous);
			MatchBlendKeys(Layer.Previous, Layer.Latest, Layer.Matches, MatchScratch);
		}
	}

	void FWorldMapDisplay::Follow(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options, bool bNewProgram, const FDisplayFrame& Shown)
	{
		BuiltOptions.reset();
		if (bNewProgram)
		{
			ScreenBefore = Shown;
			GroundScene = nullptr;
		}
		if (Program.ScreenFade().Picture != FWorldMapScreenFade::EPicture::ScreenBefore)
		{
			ScreenBefore.Clear();
		}
		const FWorldMapFrame* Latest = Program.LatestFrame();
		if (Latest == nullptr)
		{
			return;
		}
		Vram->SetUpscaled(UpscalesTextures(Options.Filter, Options.SpriteFilter));
		Vram->Follow(Program.Drawing().Vram());
		FollowGround(Program);
		const FWorldMapFrame* Previous = Program.PreviousFrame();
		bPreviousFollows = Previous != nullptr;
		// The minimap and the windows lie under the 2D layer (the fade covers them).
		Gather(*Latest, Previous, {&FWorldMapFrame::Minimap, &FWorldMapFrame::Windows}, Overlays);
		Gather(*Latest, Previous, {&FWorldMapFrame::Screen}, Fade);
		if (bPreviousFollows)
		{
			MatchWorldMapAnchors(*Previous, *Latest, AnchorMatches, MatchScratch);
		}
	}

	void FWorldMapDisplay::FollowGround(const FWorldMapProgram& Program)
	{
		const FWorldMapScene& Scene = Program.Runtime().Scene();
		const int32 Number = Program.Runtime().Context().SceneNumber;
		IScenePictures* Packs = Device.Packs();
		const uint64 Generation = Packs != nullptr ? Packs->Generation() : 0;
		if (&Scene == GroundScene && Number == GroundSceneNumber && Generation == GroundGeneration)
		{
			return;
		}
		GroundScene = &Scene;
		GroundSceneNumber = Number;
		GroundGeneration = Generation;
		Ground = Packs != nullptr ? Packs->FindWorldGround(Program.Drawing().GroundName(), Scene.Terrain.BlocksX(), Scene.Terrain.BlocksZ()) : nullptr;
	}

	void FWorldMapDisplay::BuildDraw(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options)
	{
		TexelKinds.Follow(Program.Drawing().Vram(), &Vram->Replaced());
		// Pictures of a pack since put away are gone; the next tick finds the others.
		IScenePictures* Packs = Device.Packs();
		const FWorldMapGroundPictures* Kept = Packs != nullptr && GroundGeneration == Packs->Generation() ? Ground : nullptr;
		BuildWorldMapFrameDraw(*Program.LatestFrame(), &Blend, Options, BuiltDraw, static_cast<float>(WorldMapScreenSize.Height), 1.0f, &BuiltLayout, &TexelKinds,
			Packs, &Program.Drawing().Vram(), Kept);
	}

	bool FWorldMapDisplay::Capture(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options, float Alpha, const FDisplayFrame& Shown, FDisplayFrame& Frame)
	{
		using EPicture = FWorldMapScreenFade::EPicture;
		const FWorldMapScreenFade& Shows = Program.ScreenFade();
		if (Shows.Picture == EPicture::None)
		{
			return CaptureMap(Program, Options, Alpha, Frame);
		}
		if (Shows.Level < 0)
		{
			Frame = Shown;
			return true;
		}
		// One of the world map's own fades: a picture, the GPU subtracting a level from it over the picture's rows.
		if (Shows.Picture == EPicture::ScreenBefore && !ScreenBefore.Layers.empty())
		{
			Frame = ScreenBefore;
		}
		else if (Shows.Picture == EPicture::ScreenBefore || !CaptureMap(Program, Options, 1.0f, Frame))
		{
			Frame.Screen = WorldMapScreenSize;
		}
		const uint8 Level = static_cast<uint8>(std::clamp(Shows.Level, 0, 255));
		const FDrawColor Color{Level, Level, Level};
		const std::shared_ptr<FDisplayList> List = Lists.Take();
		List->Screen = WorldMapScreenSize;
		List->Place = EDisplayPlace::Rows;
		List->bPrevious = false;
		List->Vram = Vram;
		List->Latest.Primitives.clear();
		FDrawPrimitive& Darkening = List->Latest.Primitives.emplace_back(
			MakeGouraudRect({0, 0, static_cast<int16>(WorldMapScreenSize.Width), static_cast<int16>(WorldMapScreenSize.Height)}, {Color, Color, Color, Color}));
		Darkening.bGouraud = false;
		Darkening.Blend = EDrawBlend::SemiTransparent;
		Darkening.UntexturedBlend = static_cast<EBlendMode>(Shows.Blend & 3);
		Frame.Layers.emplace_back(FDisplayListPart(List));
		return true;
	}

	void FWorldMapDisplay::AddLayer(const FLayer& Layer, EDisplayPlace Place, float Alpha, FDisplayFrame& Frame)
	{
		if (Layer.Latest.Primitives.empty())
		{
			return;
		}
		const std::shared_ptr<FDisplayList> List = Lists.Take();
		List->Screen = WorldMapScreenSize;
		List->Place = Place;
		List->Latest = Layer.Latest;
		List->bPrevious = Layer.bPrevious;
		if (Layer.bPrevious)
		{
			List->Previous = Layer.Previous;
			List->Matches = Layer.Matches;
		}
		List->Alpha = Alpha;
		List->Vram = Vram;
		Frame.Layers.emplace_back(FDisplayListPart(List));
	}

	bool FWorldMapDisplay::CaptureMap(const FWorldMapProgram& Program, const FWorldMapRenderOptions& Options, float Alpha, FDisplayFrame& Frame)
	{
		const FWorldMapFrame* Latest = Program.LatestFrame();
		if (Latest == nullptr)
		{
			return false;
		}
		const FWorldMapFrame* Previous = bPreviousFollows ? Program.PreviousFrame() : nullptr;
		BlendWorldMapFrames(*Latest, Previous, AnchorMatches, Alpha, Blend);
		UnroundWorldMapBlend(*Latest, Previous, Alpha, Blend);
		MoveWorldMapBlendToView(*Latest, Previous, Alpha, Program.LiveViewOffsets(), Blend);
		if (!BuiltOptions || !(*BuiltOptions == Options))
		{
			BuildDraw(Program, Options);
			BuiltOptions = Options;
		}
		const std::shared_ptr<FFieldSceneDraw> Draw = Draws.Take();
		*Draw = BuiltDraw;
		if (!MoveWorldMapFrameDraw(*Latest, &Blend, BuiltLayout, *Draw))
		{
			// The horizon's band wrapped into other pieces since the build: built again at this moment.
			BuildDraw(Program, Options);
			*Draw = BuiltDraw;
		}
		const auto Follow = [&]()
		{
			Vram->FollowPictures(Program.Drawing().Vram(), {nullptr, {Draw.get()}, {&Latest->Minimap, &Latest->Windows, &Latest->Screen}, Latest->TextureSeeds, {}});
		};
		Follow();
		if (TexelKinds.IsOutdated())
		{
			BuildDraw(Program, Options);
			*Draw = BuiltDraw;
			// It draws pictures that have arrived since, too.
			Follow();
		}
		Frame.Screen = WorldMapScreenSize;
		Frame.Layers.emplace_back(FDisplayScene{WorldMapScreenSize, false, NoMesh, Vram, Draw});
		AddLayer(Overlays, EDisplayPlace::Middle, Alpha, Frame);
		AddLayer(Fade, EDisplayPlace::Rows, Alpha, Frame);
		return true;
	}
}
