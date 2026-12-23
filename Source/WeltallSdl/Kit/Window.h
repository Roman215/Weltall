#pragma once

#include <SDL3/SDL_video.h>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace SdlKit
{
	/** Whether SDL draws to no screen (its offscreen and dummy video drivers, for runs nobody attends): no message is shown, no window comes into use. */
	bool IsUnattended();

	/** The game's window: its size or the whole display without a border, its icon, and the mouse it holds. */
	class FWindow
	{
	public:
		/** A size in the units the desktop gives windows. */
		struct FSize
		{
			int Width = 0;
			int Height = 0;

			auto operator<=>(const FSize&) const = default;
		};

		/** A hidden window, which Show shows; null when there can be none (SDL_GetError). */
		static std::unique_ptr<FWindow> Create(const char* Title);
		~FWindow();
		FWindow(const FWindow&) = delete;
		FWindow& operator=(const FWindow&) = delete;

		SDL_Window* Get() const { return Window; }

		void Show() { SDL_ShowWindow(Window); }
		/** A window of Size, or one of three quarters of its display for an empty one, in the middle of it; or the whole display. */
		void SetMode(bool bFullScreen, FSize Size);
		FSize Size() const;
		/** The sizes of the modes its display has, from the smallest: each a size a window fits on it. */
		std::vector<FSize> DisplaySizes() const;

		/** Whether the player has the window in use; a run nobody attends counts as in use. */
		bool HasFocus() const;

		/** The mouse held by the window, hidden, its movement alone reported; or free. */
		void HoldMouse(bool bHold);
		bool HoldsMouse() const { return bHoldsMouse; }

		/** The window's icon from a square of Size x Size pixels (RGBA, a byte each), small as they are, made larger by whole pixels where the desktop wants it. */
		void SetIcon(std::span<const std::uint8_t> Rgba, int Size);

	private:
		explicit FWindow(SDL_Window* InWindow) : Window(InWindow) {}

		SDL_Window* Window;
		bool bHoldsMouse = false;
	};
}
