#include "Display/BattlingDisplay.h"

#include "Battling/BattlingDrawing.h"
#include "Display/DisplayDevice.h"
#include "Field/FieldScene.h"
#include "Game/BattlingGameProgram.h"
#include "Graphics/Texture.h"
#include "Input/ButtonGlyphs.h"

namespace Weltall
{
	namespace
	{
		/** Battling's screen, its 2D layer in the picture's middle as the world map's is; the scene takes its rows across the picture. */
		constexpr FScreenSize BattlingScreen{FBattlingFrame::ScreenWidth, FBattlingFrame::ScreenHeight};

		/** The clear colour as the GPU fills the screen with it. */
		FFloat3 ClearColor(const FDrawColor& Color)
		{
			const auto Channel = [](uint8 Value) { return static_cast<float>(FilledChannel(Value)) / 255.0f; };
			return {Channel(Color.R), Channel(Color.G), Channel(Color.B)};
		}

		/**
		 * The world's up in view space under the scene's camera (its y runs down: the camera's second column turned the other
		 * way), so that under a depth sorting the gears' shadows are not drawn over what stands well above the ground they lie
		 * on, a gear's own legs among it.
		 */
		FFloat3 FloorUp(const FWorldMapFrame& Scene)
		{
			const FGteMatrix& Camera = Scene.Camera;
			return -FFloat3(Camera.M[0][1], Camera.M[1][1], Camera.M[2][1]).Normalized();
		}
	}

	FBattlingDisplay::FBattlingDisplay(IDisplayDevice& InDevice)
		: Device(InDevice), Vram(InDevice.MakeVram()), IconVram(InDevice.MakeVram()),
		  NoMesh(InDevice.MakeSceneMesh(FFieldSceneMesh(FFieldScene{})))
	{
	}

	FBattlingDisplay::~FBattlingDisplay() = default;

	void FBattlingDisplay::Follow(const FBattlingGameProgram& Program, const FWorldMapRenderOptions& Options, bool bNewProgram)
	{
		if (bNewProgram)
		{
			Paused.reset();
			Trails.reset();
		}
		Vram->SetUpscaled(UpscalesTextures(Options.Filter, Options.SpriteFilter));
		Vram->Follow(Program.Vram());
		const FBattlingFrame* Latest = Program.LatestFrame();
		const FBattlingFrame* Previous = Program.PreviousFrame();
		// The demonstration's frames are drawn over one another, each as it is; another demonstration starts from black.
		const bool bTrails = Latest != nullptr && Latest->bTrails;
		if (!bTrails)
		{
			Trails.reset();
		}
		else if (!Trails)
		{
			Trails = Device.MakeBuffers();
		}
		bPreviousFollows = Latest != nullptr && Previous != nullptr && !bTrails;
		if (bPreviousFollows)
		{
			MatchWorldMapAnchors(Previous->Scene, Latest->Scene, AnchorMatches, MatchScratch);
		}
	}

	std::shared_ptr<FFieldSceneDraw> FBattlingDisplay::MakeScene(const FBattlingFrame& Shown, const FWorldMapFrameBlend* Drawn, const FWorldMapRenderOptions& Options)
	{
		std::shared_ptr<FFieldSceneDraw> Draw = Draws.Take();
		BuildWorldMapFrameDraw(Shown.Scene, Drawn, Options, *Draw, static_cast<float>(BattlingScreen.Height),
			static_cast<float>(BattlingScreen.Width) / static_cast<float>(Shown.Columns));
		Draw->Background = ClearColor(Shown.Clear);
		Draw->FloorUp = FloorUp(Shown.Scene);
		if (Shown.bTrails)
		{
			Draw->bDepthBuffer = false;
		}
		return Draw;
	}

	std::shared_ptr<FDisplayList> FBattlingDisplay::MakeList(const FBattlingFrame& Shown, const FBattlingFrame* Previous, float Alpha, const IButtonGlyphs* Glyphs)
	{
		ScreenLatest.Primitives.assign(Shown.Screen.begin(), Shown.Screen.end());
		ScreenLatest.TextButtons.assign(Shown.TextButtons.begin(), Shown.TextButtons.end());
		if (Previous != nullptr)
		{
			ScreenPrevious.Primitives.assign(Previous->Screen.begin(), Previous->Screen.end());
		}
		std::shared_ptr<FDisplayList> List = Lists.Take();
		List->Screen = {Shown.Columns, BattlingScreen.Height};
		List->Place = EDisplayPlace::FrameScreen;
		List->Vram = Vram;
		List->IconVram = IconVram;
		ScreenBuilder.Screen = List->Screen;
		ScreenBuilder.Build(ScreenLatest, Previous != nullptr ? &ScreenPrevious : nullptr, Alpha, List->Latest);
		if (Glyphs != nullptr && !ScreenBuilder.TextCells.empty())
		{
			Icons.ApplyToText(List->Latest, ScreenBuilder.TextCells, *Glyphs);
			IconVram->Follow(Icons.Pictures());
		}
		return List;
	}

	void FBattlingDisplay::FollowPaused(const FBattlingFrame& Picture, const FWorldMapRenderOptions& Options, const IButtonGlyphs* Glyphs)
	{
		if (Paused && Paused->Pass == Picture.Pass && Paused->Options == Options)
		{
			return;
		}
		Paused = FPaused{nullptr, MakeScene(Picture, nullptr, Options), MakeList(Picture, nullptr, 1.0f, Glyphs), Picture.Pass, Options};
		FDisplayFrame Shown;
		Shown.Screen = BattlingScreen;
		Shown.Layers.emplace_back(FDisplayScene{BattlingScreen, false, NoMesh, Vram, Paused->Draw});
		Shown.Layers.emplace_back(FDisplayListPart(Paused->List));
		Paused->Picture = Device.MakePicture(std::move(Shown));
	}

	bool FBattlingDisplay::Capture(const FBattlingGameProgram& Program, const FWorldMapRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha,
		FDisplayFrame& Frame)
	{
		const FBattlingFrame* Latest = Program.LatestFrame();
		if (Latest == nullptr)
		{
			return false;
		}
		Frame.Screen = BattlingScreen;
		const FBattlingFrame* Previous = bPreviousFollows ? Program.PreviousFrame() : nullptr;
		const FBattlingFrame* Picture = Latest->PictureBlurs > 0 ? Program.PausedPicture() : nullptr;
		std::shared_ptr<FFieldSceneDraw> Draw;
		if (Picture != nullptr)
		{
			FollowPaused(*Picture, Options, Glyphs);
			Frame.Layers.emplace_back(FDisplayBlurredPicture{BattlingScreen, Paused->Picture, Latest->PictureBlurs});
		}
		else
		{
			Paused.reset();
			BlendWorldMapFrames(Latest->Scene, Previous != nullptr ? &Previous->Scene : nullptr, AnchorMatches, Alpha, Blend);
			Draw = MakeScene(*Latest, &Blend, Options);
			const FDisplayScene Scene{BattlingScreen, Latest->bTrails, NoMesh, Vram, Draw};
			if (Latest->bTrails)
			{
				Frame.Layers.emplace_back(FDisplayTrails{Trails, Latest->Pass, Scene});
			}
			else
			{
				Frame.Layers.emplace_back(Scene);
			}
		}
		const std::shared_ptr<FDisplayList> List = MakeList(*Latest, Previous, Alpha, Glyphs);
		Vram->FollowPictures(Program.Vram(), {nullptr, {Paused ? Paused->Draw.get() : Draw.get()}, {&List->Latest, Paused ? &Paused->List->Latest : nullptr}, {}, {}});
		if (!List->Latest.Primitives.empty())
		{
			Frame.Layers.emplace_back(FDisplayListPart(List));
		}
		return true;
	}
}
