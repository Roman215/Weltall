#include "Display/FieldDisplay.h"

#include "Display/DisplayDevice.h"
#include "Field/FieldGears.h"
#include "Field/FieldRenderState.h"
#include "Game/FieldMovie.h"
#include "Game/FieldProgram.h"
#include "Gears/GearModels.h"
#include "Input/ButtonGlyphs.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace Weltall
{
	namespace
	{
		constexpr FScreenSize FieldScreen{320, 224};
		constexpr float NeutralBrightness = 128.0f;

		double SecondsNow()
		{
			return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}
	}

	FFieldDisplay::FFieldDisplay(IDisplayDevice& InDevice)
		: Device(InDevice), Vram(InDevice.MakeVram()), IconVram(InDevice.MakeVram()), Movie(InDevice)
	{
	}

	FFieldDisplay::~FFieldDisplay() = default;

	void FFieldDisplay::Follow(const FFieldProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, bool bNewProgram,
		const FDisplayFrame& Shown)
	{
		if (bNewProgram)
		{
			ScreenBefore = Shown;
			Mesh.reset();
			Movie.Reset();
			ShownMovie = {};
			Picture.reset();
			PicturesTaken = 0;
			Pictures.clear();
			ScreenWritten.clear();
			Still.reset();
		}
		const FFieldFrame* Latest = Program.LatestFrame();
		if (Latest == nullptr)
		{
			return;
		}
		// Before the drawing moves on to the new frame: the picture is of the one shown before it.
		if (Latest->Cover.Taken != PicturesTaken)
		{
			PicturesTaken = Latest->Cover.Taken;
			TakePicture(Program, Options, Glyphs);
		}
		// A new map's frame starts its scenery, and nothing blends across it; a gear loaded or freed
		// changes the gears' part of the mesh.
		const FFieldPresenter& Drawing = Program.Drawing();
		const FEventContext& Context = Program.Runtime().Context();
		const bool bNewScene = !Mesh || Program.Runtime().MapLoads() != MeshMapLoads;
		const bool bNewSurfaces = Surfaces.Follow(Device.Packs(), Drawing.Scene(), bNewScene, Drawing.Vram(), SecondsNow());
		if (bNewScene || bNewSurfaces || Drawing.GearLayout(Context) != MeshGears)
		{
			Drawing.LayOutGears(Context, GearLayout);
			MeshGears = Drawing.GearLayout(Context);
			FFieldSceneMesh Made(Drawing.Scene(), GearLayout, MeshGears, Drawing.SpriteSheets());
			Made.DrawSurfaces(Drawing.Scene(), Surfaces);
			Mesh = Device.MakeSceneMesh(std::move(Made));
			MeshMapLoads = Program.Runtime().MapLoads();
		}
		// The screen's pixels VRAM holds go in again over each sending of the core's units, which lack them.
		Vram->SetUpscaled(UpscalesTextures(Options.Filter, Options.SpriteFilter));
		const bool bSent = Vram->Follow(Drawing.Vram());
		if (bSent || Latest->ScreenInVram != ScreenWritten)
		{
			ScreenWritten = Latest->ScreenInVram;
			WriteScreen(*Vram, ScreenWritten);
		}
		std::erase_if(Pictures, [this](const auto& Kept)
		{
			const int32 Taken = Kept.first;
			const bool bHeld = std::any_of(ScreenWritten.begin(), ScreenWritten.end(), [Taken](const FFieldScreenInVram& Region) { return Region.Taken == Taken; });
			return !bHeld && Taken != PicturesTaken;
		});
		if (const FFieldFrame* Previous = Program.PreviousFrame())
		{
			MatchBlendKeys(Previous->Screen, Latest->Screen, Matches, MatchScratch);
		}
		const FFieldMovie* FieldMovie = Program.Movie();
		// The movie's frame it ended in still shows its last picture: the field draws nothing over it before its next tick.
		if (FieldMovie == nullptr && Program.Runtime().LastFrame() == EFieldFrame::Movie && ShownMovie.Layer)
		{
			return;
		}
		if (FieldMovie != nullptr)
		{
			Movie.Follow(FieldMovie->Player(), Options.MovieFilter);
		}
		else
		{
			Movie.Reset();
		}
		if (FieldMovie == nullptr || FieldMovie->View() == EFieldMovieView::InScene || !Movie.Picture())
		{
			ShownMovie = {};
			return;
		}
		ShownMovie.bOverField = FieldMovie->View() == EFieldMovieView::OverField;
		if (!ShownMovie.Layer || ShownMovie.Layer->Picture != Movie.Picture())
		{
			const FScreenRect WholeScreen{0, 0, static_cast<int16>(FieldScreen.Width), static_cast<int16>(FieldScreen.Height)};
			ShownMovie.Layer = std::make_shared<const FDisplayMovie>(FDisplayMovie{FieldScreen, WholeScreen, Movie.Picture()});
		}
	}

	void FFieldDisplay::TakePicture(const FFieldProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs)
	{
		const FFieldFrame* Shown = Program.FrameBeforeLatest();
		if (Shown == nullptr || !Mesh)
		{
			// Before the field has shown a frame the screen holds the program before's last.
			Picture = Device.MakePicture(ScreenBefore);
		}
		else
		{
			ScreenBefore.Clear();
			// The frame shown last, whole, with the VRAM (and the screen's pixels it held) and the mesh it was drawn with.
			const FFieldPresenter& Drawing = Program.Drawing();
			const std::shared_ptr<IDisplayVram> ShownVram = Device.MakeVram();
			ShownVram->SetUpscaled(UpscalesTextures(Options.Filter, Options.SpriteFilter));
			ShownVram->Follow(Drawing.PictureVram());
			WriteScreen(*ShownVram, Shown->ScreenInVram);
			FDisplayFrame Frame;
			Add({Drawing.PictureScene(), Drawing.PictureVram(), ShownVram, *Shown}, Options, Glyphs, ShownMovie, Frame);
			Picture = Device.MakePicture(std::move(Frame));
		}
		Pictures[PicturesTaken] = Picture;
	}

	void FFieldDisplay::WriteScreen(IDisplayVram& Into, const std::vector<FFieldScreenInVram>& Written)
	{
		std::vector<FDisplayScreenWrite> Writes;
		for (const FFieldScreenInVram& Region : Written)
		{
			const auto Found = Pictures.find(Region.Taken);
			Writes.push_back({Region, Found != Pictures.end() ? Found->second : nullptr});
		}
		Into.WriteScreen(Writes);
	}

	bool FFieldDisplay::BuildScene(const FSource& Source, const FFieldRenderOptions& Options, const FDrawList& List, FFieldSceneDraw& Draw)
	{
		// The screen's pixels written into VRAM are not the core's: nothing is known of its texels then.
		const bool bKinds = Source.Now.ScreenInVram.empty();
		const auto Build = [&]()
		{
			if (bKinds)
			{
				TexelKinds.Follow(Source.SceneVram, &Source.Vram->Replaced());
			}
			return BuildFieldFrameDraw(Source.Scene, Source.Now, Source.Before, Source.Alpha, Mesh->Mesh(), Options, Draw, bKinds ? &TexelKinds : nullptr, Device.Packs(),
				&Source.SceneVram);
		};
		const auto Follow = [&]() { Source.Vram->FollowPictures(Source.SceneVram, {&Mesh->Mesh(), {&Draw}, {&List}, Source.Now.Gears.TextureSeeds, {}}); };
		bool bBlended = Build();
		Follow();
		if (bKinds && TexelKinds.IsOutdated())
		{
			bBlended = Build();
			// It draws pictures that have arrived since, too.
			Follow();
		}
		return bBlended;
	}

	std::shared_ptr<FDisplayList> FFieldDisplay::TakeList(const std::shared_ptr<IDisplayVram>& From, const FFieldRenderOptions& Options)
	{
		std::shared_ptr<FDisplayList> List = Lists.Take();
		List->Screen = FieldScreen;
		List->Place = EDisplayPlace::Middle;
		List->Compass = FDisplayCompass{Options.Compass};
		List->Latest.Primitives.clear();
		List->bPrevious = false;
		List->Alpha = 1.0f;
		List->Vram = From;
		List->IconVram = nullptr;
		return List;
	}

	FFieldDisplay::FMade FFieldDisplay::Add(const FSource& Source, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, const FShownMovie& ShownNow,
		FDisplayFrame& Frame)
	{
		const FFieldFrame& Now = Source.Now;
		FMade Made;
		Made.List = TakeList(Source.Vram, Options);
		FDisplayList& List = *Made.List;
		uint32 LayerIndex = Now.Cover.LayerIndex;
		if (ShownNow.Layer)
		{
			Frame.Layers.emplace_back(ShownNow.Layer);
			// Full screen the picture alone; over the field the message windows over it, as the frame drew them.
			if (ShownNow.bOverField)
			{
				List.Latest.Primitives.assign(Now.Screen.Primitives.begin(), Now.Screen.Primitives.end());
				ShowTextButtons(Now, Glyphs, List, LayerIndex);
				Frame.Layers.emplace_back(FDisplayListPart(Made.List));
			}
			Source.Vram->FollowPictures(Source.SceneVram, {&Mesh->Mesh(), {}, {&List.Latest}, Now.Gears.TextureSeeds, {}});
			return Made;
		}
		List.Latest.Primitives.assign(Now.Screen.Primitives.begin(), Now.Screen.Primitives.end());
		List.Alpha = Source.Alpha;
		List.bPrevious = Source.Before != nullptr;
		if (List.bPrevious)
		{
			List.Previous.Primitives.assign(Source.Before->Screen.Primitives.begin(), Source.Before->Screen.Primitives.end());
			List.Matches.assign(Matches.begin(), Matches.end());
		}
		ShowTextButtons(Now, Glyphs, List, LayerIndex);
		Made.Draw = Draws.Take();
		Made.bBlended = BuildScene(Source, Options, List.Latest, *Made.Draw);
		AddLayers(Source.Vram, Now, LayerIndex, Made, Frame);
		return Made;
	}

	void FFieldDisplay::AddLayers(const std::shared_ptr<IDisplayVram>& From, const FFieldFrame& Now, uint32 LayerIndex, const FMade& Made, FDisplayFrame& Frame)
	{
		Made.List->Compass->bInPlace = Made.Draw->bClipped;
		Made.List->Compass->bStaged = Made.Draw->PictureStretch.bStaged;
		Frame.Layers.emplace_back(FDisplayScene{FieldScreen, false, Mesh, From, Made.Draw});
		const FFieldFrameCover& Cover = Now.Cover;
		if (!Cover.bShown || !Cover.bScreen || !Picture)
		{
			Frame.Layers.emplace_back(FDisplayListPart(Made.List));
			return;
		}
		FDisplayPicture Over;
		Over.Picture = Picture;
		Over.Scale = static_cast<float>(Cover.Scale) / FFieldCover::UnitScale;
		Over.Brightness = static_cast<float>(Cover.Brightness) / NeutralBrightness;
		Over.Blend = Cover.bAdditive ? EFieldPictureBlend::Add : EFieldPictureBlend::OpaqueBlackTransparent;
		Frame.Layers.emplace_back(FDisplayListPart(Made.List, 0, LayerIndex));
		Frame.Layers.emplace_back(std::move(Over));
		Frame.Layers.emplace_back(FDisplayListPart(Made.List, LayerIndex));
	}

	void FFieldDisplay::ShowTextButtons(const FFieldFrame& Now, const IButtonGlyphs* Glyphs, FDisplayList& List, uint32& LayerIndex)
	{
		if (Glyphs == nullptr || Now.TextButtons.empty())
		{
			return;
		}
		const std::size_t Primitives = List.Latest.Primitives.size();
		Icons.ApplyToText(List.Latest, Now.TextButtons, *Glyphs, List.bPrevious ? &List.Matches : nullptr, &LayerIndex);
		if (List.Latest.Primitives.size() != Primitives)
		{
			IconVram->Follow(Icons.Pictures());
			List.IconVram = IconVram;
		}
	}

	bool FFieldDisplay::Capture(const FFieldProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha, FDisplayFrame& Frame)
	{
		const FFieldFrame* Latest = Program.LatestFrame();
		if (Latest == nullptr || !Mesh)
		{
			return false;
		}
		const FFieldPresenter& Drawing = Program.Drawing();
		const FFieldFrame* Previous = Program.PreviousFrame();
		const FMade Made = Add({Drawing.Scene(), Drawing.Vram(), Vram, *Latest, Previous, Alpha}, Options, Glyphs, ShownMovie, Frame);
		if (Made.Draw)
		{
			UnroundFieldSceneView(*Made.Draw, *Latest, Made.bBlended ? Previous : nullptr, Alpha);
			// The player's offsets show live rather than a tick behind: what the drawing shows of them moved to what they are now.
			FFieldViewOffsets Drawn = Latest->ShownOffsets;
			if (Made.bBlended && Previous != nullptr)
			{
				const FFieldViewOffsets& Before = Previous->ShownOffsets;
				Drawn.Zoom = Before.Zoom + Alpha * (Drawn.Zoom - Before.Zoom);
				Drawn.Tilt = Before.Tilt + Alpha * (Drawn.Tilt - Before.Tilt);
				Drawn.Turn = Drawn.Turn - (1.0f - Alpha) * std::remainder(Drawn.Turn - Before.Turn, 360.0f);
			}
			const FFieldPlayerCamera& Player = Program.PlayerView();
			const FFieldViewOffsets Live = Player.LiveOffsets();
			if (!(Live == Drawn))
			{
				MoveFieldSceneView(*Made.Draw, Player.UnroundedViewWithOffsets(Drawn), Player.UnroundedViewWithOffsets(Live));
			}
		}
		return true;
	}

	bool FFieldDisplay::CaptureStill(const FFieldProgram& Program, const FFieldRenderOptions& Options, FDisplayFrame& Frame)
	{
		const FFieldFrame* Latest = Program.LatestFrame();
		if (Latest == nullptr || !Mesh)
		{
			return false;
		}
		// The field does not tick under a menu: its picture is drawn once and shown again until it does, or its look changes.
		if (!Still || StillMapLoads != MeshMapLoads || StillTick != Latest->Tick || !(StillOptions == Options) || StillMesh != Mesh)
		{
			const FFieldPresenter& Drawing = Program.Drawing();
			FMade Made;
			Made.List = TakeList(Vram, Options);
			// The picture of the screen keeps its place among the layer's primitives that remain.
			uint32 LayerIndex = 0;
			for (std::size_t Index = 0; Index < Latest->Screen.Primitives.size(); ++Index)
			{
				const FDrawPrimitive& Primitive = Latest->Screen.Primitives[Index];
				if (Primitive.BlendKey == FFieldMenuShade::BlendKey)
				{
					continue;
				}
				LayerIndex += Index < Latest->Cover.LayerIndex ? 1u : 0u;
				Made.List->Latest.Primitives.push_back(Primitive);
			}
			Made.Draw = Draws.Take();
			BuildScene({Drawing.Scene(), Drawing.Vram(), Vram, *Latest}, Options, Made.List->Latest, *Made.Draw);
			FDisplayFrame Shown;
			AddLayers(Vram, *Latest, LayerIndex, Made, Shown);
			Still = Device.MakePicture(std::move(Shown));
			StillMapLoads = MeshMapLoads;
			StillTick = Latest->Tick;
			StillOptions = Options;
			StillMesh = Mesh;
		}
		FDisplayPicture Standing;
		Standing.Picture = Still;
		Standing.bStill = true;
		Frame.Layers.emplace_back(std::move(Standing));
		return true;
	}
}
