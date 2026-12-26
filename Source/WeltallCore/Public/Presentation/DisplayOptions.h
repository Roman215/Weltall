#pragma once

#include "Foundation/Types.h"
#include "Presentation/CrtLook.h"

#include <compare>
#include <vector>

namespace Weltall
{
	/** A size in display pixels, ordered by width, then height. */
	struct FDisplaySize
	{
		int32 Width = 0;
		int32 Height = 0;

		bool IsSet() const { return Width > 0 && Height > 0; }
		auto operator<=>(const FDisplaySize&) const = default;
	};

	/** The shape of the picture in the window: the window's own, or the widest of a fixed shape that fits, bars around it. */
	enum class EDisplayAspect : uint8
	{
		Window,
		Wide,
		Standard,
	};

	/** Whether the picture is drawn as a CRT shows it: a studio monitor's look, a television's, or the player's own. */
	enum class ECrtFilter : uint8
	{
		Off,
		Monitor,
		Television,
		Custom,
	};

	/** The mouse while the game is in a window: held by the game, or free to leave the window and held only while one of its buttons is. */
	enum class EWindowMouse : uint8
	{
		Captured,
		Free,
	};

	/** The graphics API the game starts with where the system has the two. */
	enum class EGraphicsApi : uint8
	{
		DirectX12,
		DirectX11,
	};

	/** How the player has the game's window. */
	struct FDisplayOptions
	{
		/** The window's size the player chose, or a phone's picture's; unset, it is as the platform opens it. */
		FDisplaySize WindowSize;
		EDisplayAspect Aspect = EDisplayAspect::Window;
		/** The game stops, its play time with it, while its window is not the one in use. */
		bool bPauseInBackground = true;
		/** The sound is heard while the window is not the one in use (and the game goes on). */
		bool bSoundInBackground = false;
		/** The game fills the display without a border (never the display's own full-screen mode); off, a window of WindowSize. */
		bool bFullScreen = false;
		ECrtFilter Crt = ECrtFilter::Off;
		/** The player's own look, which Custom draws with. */
		FCrtLook CustomCrt = FCrtLook::Monitor();
		/** Every game screen is drawn at a whole number of display pixels a pixel, the picture smaller for it (PictureArea). */
		bool bIntegerScaling = false;
		/** In full screen the game always holds the mouse. */
		EWindowMouse WindowMouse = EWindowMouse::Captured;
		EGraphicsApi Graphics = EGraphicsApi::DirectX12;
		/** The most frames drawn a second, where the system leaves that to the game; 0, as many as the screen shows. */
		int32 FrameRate = 0;

		bool operator==(const FDisplayOptions&) const = default;
	};

	/** The CRT's look in use: the chosen look's, or the player's own while Custom or off. */
	constexpr FCrtLook ShownCrtLook(const FDisplayOptions& Options)
	{
		return Options.Crt == ECrtFilter::Monitor ? FCrtLook::Monitor() : Options.Crt == ECrtFilter::Television ? FCrtLook::Television() : Options.CustomCrt;
	}

	/** The sizes the display reports for a window, the current size, whether the window can go fullscreen, and whether the graphics API can be chosen. */
	struct FDisplayModes
	{
		std::vector<FDisplaySize> WindowSizes;
		FDisplaySize Window;
		bool bSupportsFullscreen = false;
		bool bHasGraphicsApis = false;
		/** The game always fills the screen, as on a phone: the sizes are those its picture can be drawn at, all in the screen's shape. */
		bool bSizesOfPicture = false;
		/** The frame rates to choose from, in order, the screen's own the last; none where the game has no say. */
		std::vector<int32> FrameRates = {};
	};
}
