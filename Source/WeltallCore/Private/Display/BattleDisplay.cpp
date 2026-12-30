#include "Display/BattleDisplay.h"

#include "Battle/BattleRuntime.h"
#include "Battle/Show/BattleObjectsFrame.h"
#include "Battle/Show/BattlePresentation.h"
#include "Battle/Show/BattleShowFrame.h"
#include "Battle/Show/BattleShowTransition.h"
#include "Display/DisplayDevice.h"
#include "Field/FieldScene.h"
#include "Game/BattleGameProgram.h"
#include "Game/DeathblowListScreen.h"
#include "Input/ButtonGlyphs.h"

#include <utility>

namespace Weltall
{
	namespace
	{
		/**
		 * Further than any of the HUD's moving parts goes in one of the show's frames (the turn-start icon's flight, a window's
		 * growth, a gauge filled or emptied at once): a part that moved further was laid out afresh, and is drawn where it is.
		 */
		constexpr float HudBlendReach = 64.0f;
	}

	void AddBattleLayers(const std::shared_ptr<FBattleFrameDraw>& Draw, const std::shared_ptr<const IDisplaySceneMesh>& Mesh, const std::shared_ptr<IDisplayVram>& Vram,
		const std::shared_ptr<IDisplayVram>& IconVram, TDisplayPool<FDisplayList>& Lists, FDisplayFrame& Frame)
	{
		const auto AddScene = [&](const FFieldSceneDraw& Scene, bool bOver)
		{
			if (!bOver || !Scene.Runs.empty())
			{
				Frame.Layers.emplace_back(FDisplayScene{PlayScreen, bOver, Mesh, Vram, std::shared_ptr<const FFieldSceneDraw>(Draw, &Scene)});
			}
		};
		// The lists change places with those of a frame let go, so that each keeps the memory it grew to.
		const auto AddList = [&](FDrawList& Drawn, EDisplayPlace Place)
		{
			if (Drawn.Primitives.empty())
			{
				return;
			}
			const std::shared_ptr<FDisplayList> List = Lists.Take();
			List->Screen = PlayScreen;
			List->Place = Place;
			List->Vram = Vram;
			List->IconVram = IconVram;
			std::swap(List->Latest, Drawn);
			Frame.Layers.emplace_back(FDisplayListPart(List));
		};
		AddScene(Draw->Scene, false);
		AddList(Draw->Fade, EDisplayPlace::Rows);
		AddScene(Draw->OverFade, true);
		AddList(Draw->Hud, EDisplayPlace::Middle);
		AddScene(Draw->OverHud, true);
	}

	FBattleDisplay::FBattleDisplay(IDisplayDevice& InDevice)
		: Device(InDevice), Vram(InDevice.MakeVram()), NoMesh(InDevice.MakeSceneMesh(FFieldSceneMesh(FFieldScene{}))),
		  IconVram(InDevice.MakeVram()), ListVram(InDevice.MakeVram())
	{
		HudBuilder.BlendReach = HudBlendReach;
	}

	FBattleDisplay::~FBattleDisplay() = default;

	void FBattleDisplay::Follow(const FBattleGameProgram& Program, const FFieldRenderOptions& Options, bool bNewProgram, const FDisplayFrame& Shown)
	{
		bPreviousFollows = false;
		if (bNewProgram)
		{
			bKept = false;
			Transition.Reset();
			ScreenBefore = Device.MakePicture(Shown);
		}
		if (ScreenBefore && !Program.Runtime().IsInTransition())
		{
			ScreenBefore.reset();
		}
		const FBattlePresentation& Presentation = Program.Presentation();
		if (!Presentation.HasBegun())
		{
			return;
		}
		if (Presentation.Show.ScreenWave().IsRunning())
		{
			// The wave's frames show only the picture of the screen before it, drawn from VRAM as it was: the capture the wave
			// stored over the effects' VRAM is followed once it is over, and the frame after it is not blended from the one before.
			bKept = false;
			if (!ScreenWave)
			{
				ScreenWave = Device.MakePicture(Shown);
				WaveBuffers = Device.MakeBuffers();
			}
			return;
		}
		ScreenWave.reset();
		WaveBuffers.reset();
		const FBattleShowFrame& Frame = Presentation.Show.Frame();
		if (Frame.Vram != nullptr)
		{
			Vram->SetUpscaled(UpscalesTextures(Options.Filter, Options.SpriteFilter));
			Vram->Follow(*Frame.Vram);
		}
		if (!bKept || Frame.Step != LatestKept.Step)
		{
			std::swap(PreviousKept, LatestKept);
			bPreviousFollows = bKept;
			KeepBattleFrame(Frame, LatestKept);
			bKept = true;
		}
	}

	bool FBattleDisplay::Capture(const FBattleGameProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha, FDisplayFrame& Frame)
	{
		const FBattleRuntime& Runtime = Program.Runtime();
		const FBattleDefaultTransition* Shatter = Runtime.DefaultTransition();
		const FBattleScreenMesh* Mesh = Runtime.SetupTransition();
		if (Shatter != nullptr || Mesh != nullptr)
		{
			const std::shared_ptr<FBattleTransitionDraw> Draw = TransitionDraws.Take();
			if (Shatter != nullptr)
			{
				Transition.Build(*Shatter, Runtime.TransitionFrames(), Alpha, *Draw);
			}
			else
			{
				Transition.Build(*Mesh, Runtime.TransitionBuffer(), Runtime.TransitionFrames(), Alpha, *Draw);
			}
			Frame.Layers.emplace_back(FDisplayTransition{PlayScreen, ScreenBefore, Draw});
			return true;
		}
		const FBattlePresentation& Presentation = Program.Presentation();
		if (!Presentation.HasBegun())
		{
			return false;
		}
		if (ScreenWave && Presentation.Show.ScreenWave().IsRunning())
		{
			Frame.Layers.emplace_back(FDisplayScreenWave{PlayScreen, ScreenWave, WaveBuffers, BattleScreenWaveDraw(Presentation.Show.ScreenWave(), Alpha)});
			return true;
		}
		CaptureShow(Program, Options, Glyphs, Alpha, Frame);
		return true;
	}

	void FBattleDisplay::CaptureShow(const FBattleGameProgram& Program, const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha,
		FDisplayFrame& Frame)
	{
		const FBattleShowFrame& Now = Program.Presentation().Show.Frame();
		const bool bBlends = bKept && LatestKept.Step == Now.Step;
		if (bBlends)
		{
			BlendBattleFrames(LatestKept, bPreviousFollows ? &PreviousKept : nullptr, Alpha, Blend, BlendScratch);
		}
		const std::shared_ptr<FBattleFrameDraw> Draw = Draws.Take();
		const auto Build = [&]()
		{
			if (Now.Vram != nullptr)
			{
				TexelKinds.Follow(*Now.Vram, &Vram->Replaced());
			}
			BuildBattleFrameDraw(Now, bBlends ? &Blend : nullptr, Options, *Draw, Now.Vram != nullptr ? &TexelKinds : nullptr, Device.Packs());
		};
		Build();
		HudFrame.Primitives.assign(Now.Hud.Primitives.begin(), Now.Hud.Primitives.end());
		HudFrame.TextButtons.assign(Now.Hud.TextButtons.begin(), Now.Hud.TextButtons.end());
		if (Glyphs != nullptr)
		{
			Icons.PlacePrompt(HudFrame.Primitives, *Glyphs);
		}
		HudFrame.Number = Now.Step + 1;
		HudBuilder.Build(HudFrame, bBlends && bPreviousFollows ? &PreviousKept.Hud : nullptr, Alpha, Draw->Hud);
		if (Glyphs != nullptr && (!HudBuilder.Icons.empty() || !HudBuilder.TextCells.empty()))
		{
			// The pictures by their places in the list first: a text's buttons add primitives to it.
			Icons.Apply(Draw->Hud, HudBuilder.Icons, *Glyphs, Program.HudSheet(), BattleHudButtonPicturesOf(bJapaneseCommands));
			Icons.ApplyToText(Draw->Hud, HudBuilder.TextCells, *Glyphs);
			IconVram->Follow(Icons.Pictures());
		}
		if (Now.Vram != nullptr)
		{
			const auto Follow = [&]()
			{
				Vram->FollowPictures(*Now.Vram, {nullptr, {&Draw->Scene, &Draw->OverFade, &Draw->OverHud}, {&Draw->Fade, &Draw->Hud},
					Now.Objects != nullptr ? std::span<const FTexturePictureSeed>(Now.Objects->TextureSeeds) : std::span<const FTexturePictureSeed>(),
					Program.HudTextureRegions()});
			};
			Follow();
			if (TexelKinds.IsOutdated())
			{
				Build();
				// It draws pictures that have arrived since, too.
				Follow();
			}
		}

		AddBattleLayers(Draw, NoMesh, Vram, IconVram, Lists, Frame);
	}

	void FBattleDisplay::AddDeathblowList(const FDeathblowListScreen& List, const FBattleGameProgram& Program, const IButtonGlyphs* Glyphs, FDisplayFrame& Frame)
	{
		const std::shared_ptr<FDisplayList> Words = Lists.Take();
		const std::shared_ptr<FDisplayList> Buttons = Lists.Take();
		for (const std::shared_ptr<FDisplayList>& Part : {Words, Buttons})
		{
			Part->Screen = PlayScreen;
			Part->Place = EDisplayPlace::Middle;
			Part->IconVram = IconVram;
		}
		List.Build(Words->Latest, ListCells);
		Words->Vram = ListVram;
		ListVram->Follow(List.Pictures());
		ListButtons.Primitives.assign(List.Buttons().begin(), List.Buttons().end());
		ListBuilder.Build(ListButtons, nullptr, 1.0f, Buttons->Latest);
		Buttons->Vram = Vram;
		if (Glyphs != nullptr)
		{
			Icons.ApplyToText(Words->Latest, ListCells, *Glyphs);
			Icons.Apply(Buttons->Latest, ListBuilder.Icons, *Glyphs, Program.HudSheet(), BattleHudButtonPicturesOf(bJapaneseCommands));
			IconVram->Follow(Icons.Pictures());
		}
		Frame.Layers.emplace_back(FDisplayListPart(Words));
		Frame.Layers.emplace_back(FDisplayListPart(Buttons));
	}
}
