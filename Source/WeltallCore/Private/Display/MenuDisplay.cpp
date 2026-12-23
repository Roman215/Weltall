#include "Display/MenuDisplay.h"

#include "Display/DisplayDevice.h"
#include "Gears/GearModels.h"
#include "Gears/GearShopModel.h"
#include "Input/ButtonGlyphs.h"
#include "Menu/MenuGearView.h"
#include "Menu/MenuProgram.h"
#include "Menu/MenuResources.h"
#include "Menu/MenuStoreHint.h"

namespace Weltall
{
	namespace
	{
		/** Glyphs that show no binding: without the player's, a menu's button pictures stay the game's and only a frame's own keys are drawn. */
		class FNoGlyphs final : public IButtonGlyphs
		{
		public:
			FButtonGlyph Glyph(EPadButton) const override { return {}; }
			uint32 Revision() const override { return 0; }
		};
	}

	FMenuDisplay::FMenuDisplay(IDisplayDevice& InDevice) : Device(InDevice), Vram(InDevice.MakeVram()), IconVram(InDevice.MakeVram())
	{
	}

	FMenuDisplay::~FMenuDisplay() = default;

	std::optional<FError> FMenuDisplay::Follow(const FMenuProgram& Menu, const FFieldRenderOptions& Options)
	{
		const FMenuFrame& Snapshot = Menu.Snapshot();
		if (Snapshot.Number == 0)
		{
			return std::nullopt;
		}
		if (Latest >= 0)
		{
			const uint32 LatestNumber = Frames[static_cast<std::size_t>(Latest)].Number;
			if (Snapshot.Number == LatestNumber)
			{
				return std::nullopt;
			}
			// A frame numbered before the latest kept is a new menu's: nothing blends across menus.
			if (Snapshot.Number < LatestNumber)
			{
				Reset();
			}
		}
		const int32 Next = Latest < 0 ? 0 : 1 - Latest;
		FMenuFrame& Kept = Frames[static_cast<std::size_t>(Next)];
		Kept.Primitives.assign(Snapshot.Primitives.begin(), Snapshot.Primitives.end());
		AddStorePairHint(Snapshot.Stores, Menu.Resources().Sheet(), Kept.Primitives);
		Kept.Layer = Snapshot.Layer;
		Kept.Gear = Snapshot.Gear;
		Kept.Keys = Snapshot.Keys;
		Kept.Number = Snapshot.Number;
		std::optional<FError> Error;
		const FGearShopModel* Model = Menu.GearModel();
		bGearScene = Model != nullptr;
		if (Model != nullptr)
		{
			Error = FollowGear(*Model, Snapshot, Options, static_cast<std::size_t>(Next));
		}
		bPrevious = Latest >= 0;
		Latest = Next;
		Vram->SetUpscaled(UpscalesTextures(Options.Filter, Options.SpriteFilter));
		Vram->Follow(Menu.Vram());
		SourceVram = &Menu.Vram();
		Sheet = &Menu.Resources().Sheet();
		return Error;
	}

	std::optional<FError> FMenuDisplay::FollowGear(const FGearShopModel& Model, const FMenuFrame& Snapshot, const FFieldRenderOptions& Options, std::size_t Next)
	{
		const FGearModels& Models = Model.Models();
		if (!GearMesh || MeshModels != &Models || GearMesh->Mesh().GearLayout() != Models.Revision)
		{
			LayOutFieldGears(Models, GearLayout);
			GearMesh = Device.MakeSceneMesh(FFieldSceneMesh(NoScenery, GearLayout, Models.Revision));
			MeshModels = &Models;
		}
		FFieldFrame& Frame = GearFrames[Next];
		std::optional<FError> Error = EvaluateGearShopFrame(Model, Snapshot.Gear, Snapshot.Number, Options.Culling, Frame);
		if (Error)
		{
			Frame.bSceneDrawn = false;
			Frame.Order.clear();
		}
		return Error;
	}

	void FMenuDisplay::Reset()
	{
		Latest = -1;
		bPrevious = false;
		Sheet = nullptr;
		bGearScene = false;
		GearMesh.reset();
		MeshModels = nullptr;
		SourceVram = nullptr;
	}

	void FMenuDisplay::Capture(const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha, FDisplayFrame& Frame)
	{
		if (Latest < 0)
		{
			return;
		}
		const std::size_t Now = static_cast<std::size_t>(Latest);
		std::shared_ptr<FFieldSceneDraw> Gear;
		if (!IsOverPicture())
		{
			// The screen's rows black, the gear drawn on the field's widened screen.
			Gear = Draws.Take();
			BuildFieldFrameDraw(NoScenery, GearFrames[Now], bPrevious ? &GearFrames[1 - Now] : nullptr, Alpha, GearMesh->Mesh(), Options, *Gear);
			Frame.Layers.emplace_back(FDisplayScene{MenuScreenSize, false, GearMesh, Vram, Gear});
		}
		// The menu's frame is drawn between two of its frames already: one list, drawn as it is.
		const std::shared_ptr<FDisplayList> List = Lists.Take();
		List->Screen = MenuScreenSize;
		List->Vram = Vram;
		List->IconVram = IconVram;
		Builder.Build(Frames[Now], bPrevious ? &Frames[1 - Now] : nullptr, Alpha, List->Latest);
		if (Sheet != nullptr && !Builder.Icons.empty())
		{
			static const FNoGlyphs NoGlyphs;
			Icons.Apply(List->Latest, Builder.Icons, Glyphs != nullptr ? *Glyphs : NoGlyphs, *Sheet, MenuSheetButtonPicturesOf(bJapaneseCommands), Frames[Now].Keys);
			IconVram->Follow(Icons.Pictures());
		}
		if (SourceVram != nullptr)
		{
			Vram->FollowPictures(*SourceVram, {Gear ? &GearMesh->Mesh() : nullptr, {Gear.get()}, {&List->Latest},
				Gear ? std::span<const FTexturePictureSeed>(GearFrames[Now].Gears.TextureSeeds) : std::span<const FTexturePictureSeed>(), {}});
		}
		Frame.Layers.emplace_back(FDisplayListPart(List));
	}
}
