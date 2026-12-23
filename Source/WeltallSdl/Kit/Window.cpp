#include "Kit/Window.h"

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_surface.h>

#include <algorithm>
#include <string_view>

namespace SdlKit
{
	namespace
	{
		/** The sizes of the icon's pictures, in its own pixels: the title bar's to the task switcher's. */
		constexpr int IconScales[] = {2, 3, 4, 16};

		SDL_Surface* ScaledIcon(std::span<const std::uint8_t> Rgba, int Size, int Scale)
		{
			SDL_Surface* Icon = SDL_CreateSurface(Size * Scale, Size * Scale, SDL_PIXELFORMAT_RGBA32);
			for (int Y = 0; Icon != nullptr && Y < Icon->h; ++Y)
			{
				std::uint8_t* Row = static_cast<std::uint8_t*>(Icon->pixels) + Y * Icon->pitch;
				for (int X = 0; X < Icon->w; ++X)
				{
					const auto From = Rgba.begin() + (Y / Scale * Size + X / Scale) * 4;
					std::copy(From, From + 4, Row + X * 4);
				}
			}
			return Icon;
		}
	}

	bool IsUnattended()
	{
		const char* Driver = SDL_GetCurrentVideoDriver();
		const std::string_view Name = Driver != nullptr ? Driver : "";
		return Name.empty() || Name == "offscreen" || Name == "dummy";
	}

	std::unique_ptr<FWindow> FWindow::Create(const char* Title)
	{
		SDL_Window* Window = SDL_CreateWindow(Title, 1280, 960, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
		return std::unique_ptr<FWindow>(Window != nullptr ? new FWindow(Window) : nullptr);
	}

	FWindow::~FWindow()
	{
		SDL_DestroyWindow(Window);
	}

	void FWindow::SetMode(bool bFullScreen, FSize Size)
	{
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
		// A phone's window is the whole screen, without the system's bars over it.
		bFullScreen = true;
#endif
		// Without a display mode of its own, a full-screen window takes the desktop's and has no border.
		SDL_SetWindowFullscreenMode(Window, nullptr);
		SDL_SetWindowFullscreen(Window, bFullScreen);
		if (bFullScreen)
		{
			return;
		}
		const SDL_DisplayMode* Desktop = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(Window));
		if (Size == FSize{} && Desktop != nullptr)
		{
			Size = {Desktop->w * 3 / 4, Desktop->h * 3 / 4};
		}
		if (Size != FSize{})
		{
			SDL_SetWindowSize(Window, Size.Width, Size.Height);
			SDL_SetWindowPosition(Window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
		}
	}

	FWindow::FSize FWindow::Size() const
	{
		FSize Size;
		SDL_GetWindowSize(Window, &Size.Width, &Size.Height);
		return Size;
	}

	std::vector<FWindow::FSize> FWindow::DisplaySizes() const
	{
		std::vector<FSize> Sizes;
		const SDL_DisplayID Display = SDL_GetDisplayForWindow(Window);
		const SDL_DisplayMode* Desktop = SDL_GetDesktopDisplayMode(Display);
		int Count = 0;
		SDL_DisplayMode** Modes = SDL_GetFullscreenDisplayModes(Display, &Count);
		for (int Index = 0; Index < Count; ++Index)
		{
			Sizes.push_back({Modes[Index]->w, Modes[Index]->h});
		}
		SDL_free(Modes);
		if (Desktop != nullptr)
		{
			Sizes.push_back({Desktop->w, Desktop->h});
			std::erase_if(Sizes, [Desktop](const FSize& Size) { return Size.Width > Desktop->w || Size.Height > Desktop->h; });
		}
		std::sort(Sizes.begin(), Sizes.end());
		Sizes.erase(std::unique(Sizes.begin(), Sizes.end()), Sizes.end());
		return Sizes;
	}

	bool FWindow::HasFocus() const
	{
		return IsUnattended() || (SDL_GetWindowFlags(Window) & SDL_WINDOW_INPUT_FOCUS) != 0;
	}

	void FWindow::HoldMouse(bool bHold)
	{
		if (bHold != bHoldsMouse)
		{
			bHoldsMouse = bHold;
			SDL_SetWindowRelativeMouseMode(Window, bHold);
		}
	}

	void FWindow::SetIcon(std::span<const std::uint8_t> Rgba, int Size)
	{
		SDL_Surface* Icon = ScaledIcon(Rgba, Size, 1);
		if (Icon == nullptr)
		{
			return;
		}
		for (const int Scale : IconScales)
		{
			if (SDL_Surface* Larger = ScaledIcon(Rgba, Size, Scale))
			{
				SDL_AddSurfaceAlternateImage(Icon, Larger);
				SDL_DestroySurface(Larger);
			}
		}
		SDL_SetWindowIcon(Window, Icon);
		SDL_DestroySurface(Icon);
	}
}
