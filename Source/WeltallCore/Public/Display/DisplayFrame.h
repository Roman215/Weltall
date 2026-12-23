#pragma once

#include "Foundation/Types.h"
#include "Presentation/DrawList.h"
#include "Presentation/DrawListBatch.h"
#include "Presentation/GameScreen.h"
#include "Presentation/ScreenLayout.h"
#include "Scene/BattleScreenWaveDraw.h"
#include "Scene/BattleTransitionDraw.h"
#include "Scene/FieldPictureDraw.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace Weltall
{
	class IDisplayBuffers;
	class IDisplayMoviePicture;
	class IDisplayPicture;
	class IDisplaySceneMesh;
	class IDisplayVram;
	struct FFieldSceneDraw;

	/** Where a layer's screen lies in the picture. */
	enum class EDisplayPlace : uint8
	{
		/** In the picture's middle, as the area lays out screens. */
		Middle,
		/** Its rows there, its columns across the whole of the picture: a fade as wide as the scene it is over. */
		Rows,
		/** Where the frame's screen lies, whose rows it has: its own columns may be more. */
		FrameScreen,
		/** In the corner of the frame's rows that the battle speed's mark has (PlaceBattleSpeedMark). */
		SpeedMark,
	};

	/** How a 2D layer's right-anchored primitives, the field's compass, are placed. */
	struct FDisplayCompass
	{
		/** Where, as the player chose. */
		ECompassPlacement Placement{};
		/** Left where the game draws it: a movie shows, or the scripts narrow the scene. */
		bool bInPlace = true;
		/** Kept within the part of the picture a scene staged before a painted one takes (FieldPictureArea). */
		bool bStaged = false;
	};

	/**
	 * A 2D layer's list: the latest tick's and, where it blends, the one before with their pairs (MatchBlendKeys), drawn Alpha
	 * of the way between the two from Vram, and from IconVram what names the button pictures' (FMenuButtonIcons::PicturesVram).
	 */
	struct FDisplayList
	{
		FScreenSize Screen;
		EDisplayPlace Place = EDisplayPlace::Middle;
		std::optional<FDisplayCompass> Compass;
		FDrawList Latest;
		FDrawList Previous;
		std::vector<int32> Matches;
		bool bPrevious = false;
		float Alpha = 1.0f;
		std::shared_ptr<IDisplayVram> Vram;
		std::shared_ptr<IDisplayVram> IconVram;
	};

	/** A 2D layer: a list, or the stretch of its primitives from First up to End. */
	struct FDisplayListPart
	{
		static constexpr std::size_t All = static_cast<std::size_t>(-1);

		FDisplayListPart(std::shared_ptr<const FDisplayList> InList, std::size_t InFirst = 0, std::size_t InEnd = All)
			: List(std::move(InList)), First(InFirst), End(InEnd)
		{
		}

		std::shared_ptr<const FDisplayList> List;
		std::size_t First;
		std::size_t End;
	};

	/** A movie's picture, its top left Window.Width x Window.Height pixels at Window's place on a screen; black before its first. */
	struct FDisplayMovie
	{
		FScreenSize Screen;
		FScreenRect Window;
		std::shared_ptr<IDisplayMoviePicture> Picture;
	};

	/** A 3D scene, over Screen's rows across the picture. */
	struct FDisplayScene
	{
		FScreenSize Screen;
		/** Drawn over what the frame holds, neither cleared nor sorted by depth: what a battle draws over its fade. */
		bool bOver = false;
		std::shared_ptr<const IDisplaySceneMesh> Mesh;
		std::shared_ptr<IDisplayVram> Vram;
		std::shared_ptr<const FFieldSceneDraw> Draw;
	};

	/** A picture of an earlier frame, over the whole of the picture's area. */
	struct FDisplayPicture
	{
		std::shared_ptr<IDisplayPicture> Picture;
		/** The frame standing still: drawn as it was, whatever it draws beside its area too. */
		bool bStill = false;
		/** Otherwise its size about the area's middle, its texels' modulation, and how it is drawn over what the frame holds. */
		float Scale = 1.0f;
		float Brightness = 1.0f;
		EFieldPictureBlend Blend = EFieldPictureBlend::Opaque;
	};

	/** A picture of an earlier frame blurred so many times, as the console's 2 x 2 means of its screen's pixels, over Screen's rows. */
	struct FDisplayBlurredPicture
	{
		FScreenSize Screen;
		std::shared_ptr<IDisplayPicture> Picture;
		int32 Blurs = 0;
	};

	/** A battle's opening transition: the picture of the screen before it in triangles, over Screen's rows. */
	struct FDisplayTransition
	{
		FScreenSize Screen;
		std::shared_ptr<IDisplayPicture> Picture;
		std::shared_ptr<const FBattleTransitionDraw> Draw;
	};

	/** A battle's screen wave: the picture of the screen before it in the wave's mesh, over the frames before it in Buffers. */
	struct FDisplayScreenWave
	{
		FScreenSize Screen;
		std::shared_ptr<IDisplayPicture> Picture;
		std::shared_ptr<IDisplayBuffers> Buffers;
		FBattleScreenWaveDraw Draw;
	};

	/** The arena's demonstration: a scene drawn over the frames before it, dimmed, in Buffers. */
	struct FDisplayTrails
	{
		std::shared_ptr<IDisplayBuffers> Buffers;
		/** The program's pass the scene was drawn in, which it goes into the buffers for once. */
		uint32 Pass = 0;
		FDisplayScene Scene;
	};

	using FDisplayLayer = std::variant<FDisplayListPart, std::shared_ptr<const FDisplayMovie>, FDisplayScene, FDisplayPicture, FDisplayBlurredPicture,
		FDisplayTransition, FDisplayScreenWave, FDisplayTrails>;

	/**
	 * What the display shows of the game at a moment: its layers, each drawn over the ones before it, on black. A frame
	 * stays as it is once captured, whatever the game does, so it can be drawn later and on another thread.
	 */
	struct FDisplayFrame
	{
		/** The game screen whose rows the frame shows: a CRT's lines follow them, and the picture's area holds them. */
		FScreenSize Screen = PlayScreen;
		std::vector<FDisplayLayer> Layers;

		/** A blank frame, its memory kept. */
		void Clear()
		{
			Screen = PlayScreen;
			Layers.clear();
		}
	};

	/** The display pixels List's screen covers in a frame of FrameScreen drawn in Area. */
	WELTALLCORE_API FDisplayRect DisplayListRect(const FDisplayList& List, const FPictureArea& Area, FScreenSize FrameScreen);

	/** Part as the draw-list renderers take it in Area; bTouchOverlay: the touch controls lie over the picture, which the compass stays clear of. */
	WELTALLCORE_API FDrawListFrame DisplayListFrame(const FDisplayListPart& Part, const FPictureArea& Area, bool bTouchOverlay);

	/** A stretch of a layer's primitives, First up to End, that draws from one VRAM. */
	struct FDisplayListStretch
	{
		std::size_t First = 0;
		std::size_t End = 0;
		const IDisplayVram* Vram = nullptr;
	};

	/** The stretch of List's primitives from First on, before End, that draw from the same VRAM as the first; empty at the end. */
	WELTALLCORE_API FDisplayListStretch NextDisplayListStretch(const FDisplayList& List, std::size_t First, std::size_t End);
}
