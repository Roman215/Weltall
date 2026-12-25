#pragma once

#include "Foundation/Types.h"
#include "Game/ScreenLineDrawing.h"
#include "Graphics/Vram.h"
#include "Presentation/DrawList.h"

#include <array>
#include <deque>
#include <string>

namespace Weltall
{
	class FMesFont;
	struct FImageRgba8;

	/**
	 * What an achievement's unlocking shows over the game at the screen's top left, under a save state's line: that one is
	 * unlocked, its title with its points, and its picture before them. Held a while, then faded, counted in real time;
	 * the next one waits until it is gone.
	 */
	class FAchievementBanner
	{
	public:
		static constexpr double HoldSeconds = 5.0;
		static constexpr double FadeSeconds = 0.5;
		/** Its lists, each with a picture of its own: the two lines, then the achievement's picture. */
		static constexpr int32 PartCount = 3;

		/** Picture: the name its picture goes by. */
		WELTALLCORE_API void Show(const std::string& Title, int32 Points, std::string Picture);
		WELTALLCORE_API void Advance(double Seconds);

		bool IsShown() const { return !Waiting.empty(); }
		/** The picture still to be given for the one shown; empty where there is none to give. */
		WELTALLCORE_API std::string WantedPicture() const;
		WELTALLCORE_API void SetPicture(const FImageRgba8& Image);

		/** How strongly it is drawn, 255 while held, down to 0 as it fades. */
		WELTALLCORE_API int32 Strength() const;

		/** Its parts at their strength, over the 320 x 224 game screen, their textures in Pictures(). */
		WELTALLCORE_API void Build(const FMesFont& Font, std::array<FDrawList, PartCount>& Out);
		WELTALLCORE_API const FVram& Pictures(int32 Part) const;

	private:
		struct FUnlocked
		{
			std::string Title;
			std::string Picture;
		};

		std::deque<FUnlocked> Waiting;
		double Age = 0.0;
		std::array<FScreenLineDrawing, 2> Lines;
		FVram PictureVram;
		bool bPictured = false;
	};
}
