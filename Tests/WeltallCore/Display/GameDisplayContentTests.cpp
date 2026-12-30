#include "Display/GameDisplay.h"
#include "FakeDisplayDevice.h"
#include "Game/BattleGameProgram.h"
#include "Game/GameLoop.h"
#include "Game/GameSession.h"
#include "Game/GameStagedState.h"
#include "Game/GameStaging.h"
#include "Game/GameState.h"
#include "Game/KernelState.h"
#include "Game/WorldMapProgram.h"
#include "Graphics/TexelKinds.h"
#include "Menu/MenuGameMenus.h"
#include "Menu/MenuUpdates.h"
#include "../Scene/FakeScenePictures.h"
#include "Support/GameDiscs.h"
#include "Support/PlayedRun.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Weltall;

// The game's display frame by frame, as every frontend shows it: which layers each of its programs' frames has.

namespace
{
	/** Map 15: a forest the leader can walk in at once. */
	constexpr uint16 ForestMap = 15;

	/** A played game whose display takes a frame every display frame. */
	struct FShownRun final : Testing::FPlayedRun
	{
		explicit FShownRun(const FIso9660& Disc, const FPlayerSettings& Settings = {}) : FPlayedRun(Disc, Settings) {}

		void StartConsole() override
		{
			FPlayedRun::StartConsole();
			Display.StartConsole(*Run);
		}

		void Follow(bool bNewProgram) override
		{
			FPlayedRun::Follow(bNewProgram);
			Display.Follow(*Run, bNewProgram);
		}

		void Show(int32 DisplayFrames)
		{
			for (int32 Shown = 0; Shown < DisplayFrames; ++Shown)
			{
				Play(1);
				Display.Capture(*Run, Frame);
			}
		}

		/** Shows the game until Reached says of the frame shown that it is there, for at most Seconds. */
		template <typename FReached>
		bool ShowUntil(int32 Seconds, FReached&& Reached)
		{
			for (int32 Shown = 0; Shown < Seconds * 60; ++Shown)
			{
				Show(1);
				if (Reached())
				{
					return true;
				}
			}
			return false;
		}

		template <typename FLayer>
		const FLayer* Layer(std::size_t Index) const
		{
			return Index < Frame.Layers.size() ? std::get_if<FLayer>(&Frame.Layers[Index]) : nullptr;
		}

		Testing::FFakeDisplayDevice Device;
		FGameDisplay Display{Device, "1.0"};
		FDisplayFrame Frame;
	};

	const FDisplayFrame& ShownIn(const std::shared_ptr<IDisplayPicture>& Picture)
	{
		REQUIRE(Picture != nullptr);
		return static_cast<const Testing::FFakeDisplayDevice::FPictureKept&>(*Picture).Shown;
	}

	/** The frame in which a pack's pictures come to stand for a scene's textures is drawn for their holes, not for the textures' own. */
	void CheckPicturesHolesAreKnown(FShownRun& Game)
	{
		const auto HasWholeRuns = [&Game] { return std::ranges::any_of(Game.Layer<FDisplayScene>(0)->Draw->Runs, &FFieldDrawRun::bWhole); };
		CHECK(HasWholeRuns());
		*Game.Device.PictureKinds = TexelKinds::Any;
		Game.Show(1);
		CHECK_FALSE(HasWholeRuns());
		*Game.Device.PictureKinds = 0;
		Game.Show(1);
		CHECK(HasWholeRuns());
	}

	/** A sprite's picture that arrives while the scene's are followed is drawn in that frame, and followed for it: without, nothing would be drawn there. */
	void CheckLatePicturesAreFollowed(FShownRun& Game)
	{
		Testing::FFakeScenePictures Packs;
		Packs.SpriteFrame = FSpriteFrameLookup{};
		Packs.SpriteFrame->Image = std::make_shared<FTextureModImage>();
		Packs.SpriteFrame->Width = 8;
		Packs.SpriteFrame->Height = 8;
		Packs.SpriteFrame->Corners = {{{0, 0}, {64, 0}, {0, 64}, {64, 64}}};
		Packs.SpriteFrame->View = FDrawnPicture::FirstView;
		Packs.bReadsInTime = false;
		Game.Device.TexturePacks = &Packs;
		*Game.Device.WhileFollowed = [&Packs]() { Packs.bRead = true; };
		*Game.Device.PictureKinds = TexelKinds::Any;
		Game.Show(1);
		const FDisplayScene& Scene = *Game.Layer<FDisplayScene>(0);
		const auto& Followed = static_cast<const Testing::FFakeDisplayDevice::FVramKept&>(*Scene.Vram).PicturesDrawn;
		CHECK_FALSE(Scene.Draw->Pictures.empty());
		CHECK(std::ranges::all_of(Scene.Draw->Pictures, [&Followed](const FDrawnPicture& Picture) { return std::ranges::find(Followed, Picture.Region) != Followed.end(); }));
		*Game.Device.WhileFollowed = nullptr;
		*Game.Device.PictureKinds = 0;
		Game.Device.TexturePacks = nullptr;
		Game.Show(1);
	}
}

TEST_CASE("The field is shown as its scene under its 2D layer, and stands still under a menu", "[Display][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FShownRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	REQUIRE(Game.ShowUntil(10, [&] { return Game.Layer<FDisplayScene>(0) != nullptr && !Game.Layer<FDisplayScene>(0)->Draw->Runs.empty(); }));
	Game.Show(60);
	const FDisplayScene* Scene = Game.Layer<FDisplayScene>(0);
	REQUIRE(Scene != nullptr);
	CHECK(Scene->Screen == FScreenSize{320, 224});
	CHECK_FALSE(Scene->bOver);
	CHECK(Scene->Mesh->Mesh().States().size() > 500);
	const FDisplayListPart* Layer = Game.Layer<FDisplayListPart>(1);
	REQUIRE(Layer != nullptr);
	CHECK(Layer->List->Vram == Scene->Vram);
	REQUIRE(Layer->List->Compass.has_value());
	CHECK_FALSE(Layer->List->Compass->bInPlace);
	CHECK(Layer->List->bPrevious);

	// A frame captured stays as it is while the game goes on, and its scenery is one mesh.
	const FDisplayFrame Kept = Game.Frame;
	const FFieldSceneDraw Drawn = *Scene->Draw;
	const int32 Meshes = Game.Device.MeshesMade;
	Game.Show(120);
	CHECK(std::get<FDisplayScene>(Kept.Layers[0]).Draw->Runs.size() == Drawn.Runs.size());
	CHECK(std::get<FDisplayScene>(Kept.Layers[0]).Draw.get() != Game.Layer<FDisplayScene>(0)->Draw.get());
	CHECK(Game.Device.MeshesMade == Meshes);
	CheckPicturesHolesAreKnown(Game);
	CheckLatePicturesAreFollowed(Game);

	// The menu lies over the field's last picture, made once.
	REQUIRE(RequestMenu(Game.Run->Loop(), 0, 0));
	REQUIRE(Game.ShowUntil(10, [&] { return Game.Layer<FDisplayPicture>(0) != nullptr; }));
	const FDisplayPicture Still = *Game.Layer<FDisplayPicture>(0);
	CHECK(Still.bStill);
	const FDisplayFrame& Under = ShownIn(Still.Picture);
	REQUIRE(Under.Layers.size() == 2);
	CHECK(std::get_if<FDisplayScene>(&Under.Layers[0]) != nullptr);
	const std::size_t Pictures = Game.Device.Pictures.size();
	Game.Show(60);
	REQUIRE(Game.Layer<FDisplayPicture>(0) != nullptr);
	CHECK(Game.Layer<FDisplayPicture>(0)->Picture == Still.Picture);
	CHECK(Game.Device.Pictures.size() == Pictures);
	const FDisplayListPart* Menu = Game.Layer<FDisplayListPart>(1);
	REQUIRE(Menu != nullptr);
	CHECK_FALSE(Menu->List->Latest.Primitives.empty());
	CHECK_FALSE(Menu->List->Compass.has_value());
}

TEST_CASE("The title has the port's version over it, and a line more once a newer version is known", "[Display][Content][Updates]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	class FNewest final : public IMenuUpdates
	{
	public:
		FUpdateNews News() override { return Known; }
		bool Check() override { return false; }
		bool OpenPage() override { return false; }
		FUpdateNews Known;
	} Newest;
	FShownRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(FKernelState::TitleMap));
	Game.Run->Menus().SetUpdates(&Newest);
	const auto Marked = [&](std::size_t Lines)
	{
		return Game.ShowUntil(30, [&]
		{
			std::size_t Shown = 0;
			for (const FDisplayLayer& Layer : Game.Frame.Layers)
			{
				const FDisplayListPart* Part = std::get_if<FDisplayListPart>(&Layer);
				// A line of the mark: its outlines and its letters, a sprite each, under the logo.
				Shown += Part != nullptr && Part->List->Latest.Primitives.size() == 2 && Part->List->Latest.Primitives[0].Corners[0].Y >= 134.0f ? 1 : 0;
			}
			return Shown == Lines;
		});
	};
	REQUIRE(Marked(1));
	Newest.Known = {EUpdateState::Asking};
	Game.Show(2);
	CHECK(Marked(1));
	Newest.Known = {EUpdateState::Newer, "9.9.9"};
	CHECK(Marked(2));
}

TEST_CASE("A battle breaks the picture of the field into its transition, then shows its scene under its fade and HUD", "[Display][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FShownRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Show(180);
	REQUIRE(RequestBattle(Game.Run->Loop(), 1, 0));
	REQUIRE(Game.ShowUntil(20, [&] { return Game.Layer<FDisplayTransition>(0) != nullptr; }));
	const FDisplayTransition Transition = *Game.Layer<FDisplayTransition>(0);
	CHECK(std::get_if<FDisplayScene>(&ShownIn(Transition.Picture).Layers.at(0)) != nullptr);
	CHECK_FALSE(Transition.Draw->Vertices.empty());
	Game.Show(6);
	REQUIRE(Game.Layer<FDisplayTransition>(0) != nullptr);
	CHECK(Game.Layer<FDisplayTransition>(0)->Picture == Transition.Picture);

	REQUIRE(Game.ShowUntil(20, [&] { return Game.Layer<FDisplayScene>(0) != nullptr && Game.Frame.Layers.size() > 1; }));
	Game.Show(180);
	const FDisplayScene* Scene = Game.Layer<FDisplayScene>(0);
	REQUIRE(Scene != nullptr);
	CHECK_FALSE(Scene->Draw->Runs.empty());
	CHECK(Scene->Draw->DynamicPolygons.size() > 100);
	const bool bHud = std::any_of(Game.Frame.Layers.begin(), Game.Frame.Layers.end(), [](const FDisplayLayer& Layer)
	{
		const FDisplayListPart* Part = std::get_if<FDisplayListPart>(&Layer);
		return Part != nullptr && Part->List->Place == EDisplayPlace::Middle && !Part->List->Latest.Primitives.empty();
	});
	CHECK(bHud);
	CheckPicturesHolesAreKnown(Game);
	CheckLatePicturesAreFollowed(Game);
}

TEST_CASE("The world map fades in from black under its own layers, everything in range drawn for a wide display", "[Display][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FShownRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Show(180);
	constexpr uint16 Place = 0x401;
	constexpr uint16 CameraYaw = 0xC00;
	REQUIRE(RequestWorldMap(Game.Run->Loop(), Game.Run->Session()->Game(), Place, 1, CameraYaw, 1));
	REQUIRE(Game.ShowUntil(20, [&] { return Game.Run->Loop()->WorldMap() != nullptr && Game.Run->Loop()->WorldMap()->LatestFrame() != nullptr; }));
	Game.Show(180);
	CHECK(Game.Frame.Screen == WorldMapScreenSize);
	const FDisplayScene* Scene = Game.Layer<FDisplayScene>(0);
	REQUIRE(Scene != nullptr);
	CHECK(Scene->Screen == WorldMapScreenSize);
	CHECK_FALSE(Scene->Draw->Runs.empty());
	// Drawn as the wide display needs it: which triangles face the eye is left to where it draws them.
	const std::vector<FWorldMapPolygon>& Polygons = Game.Run->Loop()->WorldMap()->LatestFrame()->Polygons;
	CHECK(std::any_of(Polygons.begin(), Polygons.end(), [](const FWorldMapPolygon& Polygon) { return Polygon.bOneSided; }));
	CheckPicturesHolesAreKnown(Game);
	CheckLatePicturesAreFollowed(Game);
}

TEST_CASE("The arena shows its scene under a 2D layer that lies where the frame's screen does", "[Display][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FShownRun Game(*Disc);
	REQUIRE_FALSE(Game.Run->EnterField(ForestMap));
	Game.Show(180);
	REQUIRE(RequestArena(Game.Run->Loop(), {0, 0, 0, 1, 1, 0}));
	REQUIRE(Game.ShowUntil(30, [&] { return Game.Run->Loop()->Battling() != nullptr && Game.Layer<FDisplayScene>(0) != nullptr && !Game.Layer<FDisplayScene>(0)->Draw->Runs.empty(); }));
	Game.Show(60);
	const FDisplayScene* Scene = Game.Layer<FDisplayScene>(0);
	REQUIRE(Scene != nullptr);
	CHECK(Scene->Screen == Game.Frame.Screen);
	const FDisplayListPart* Layer = Game.Layer<FDisplayListPart>(1);
	REQUIRE(Layer != nullptr);
	CHECK(Layer->List->Place == EDisplayPlace::FrameScreen);
	CHECK(Layer->List->Screen.Height == Scene->Screen.Height);
}
