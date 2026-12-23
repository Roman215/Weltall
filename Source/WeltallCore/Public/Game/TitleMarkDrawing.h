#pragma once

#include "Field/FieldRenderState.h"
#include "Foundation/Types.h"
#include "Game/ScreenLineDrawing.h"

#include <string>
#include <string_view>

namespace Weltall
{
	class FMesFont;

	/**
	 * A line of the port's on the title screen, drawn over the title's picture and its menu: its name and version,
	 * "Weltall 0.8.1", and under them that a newer one is out.
	 */
	class FTitleMarkDrawing
	{
	public:
		WELTALLCORE_API static std::string Text(std::string_view Version);

		/**
		 * The mark's strength (0 to 255) over the title's field as Render draws it: as bright as its fades leave the picture,
		 * and the menu's shade where the picture is not the one under an open menu (which shades it itself); none once the
		 * title's picture, its backdrop, is hidden, nor while the defeat's picture holds its place (the game over).
		 */
		WELTALLCORE_API static int32 Strength(const FFieldRenderState& Render, bool bUnderMenu);

		/** Line, Row lines under the version's own place, at Level (0 to 255) as a list over the 320 x 224 game screen, its textures in Pictures(). */
		WELTALLCORE_API void Build(std::string_view Line, int32 Row, int32 Level, const FMesFont& Font, FDrawList& Out);

		const FVram& Pictures() const { return Words.Pictures(); }

	private:
		FScreenLineDrawing Words;
	};
}
