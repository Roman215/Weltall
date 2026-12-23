#pragma once

#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "Field/FieldRenderOptions.h"

#include <memory>

namespace Weltall
{
	class FMoviePlayer;
	class IDisplayDevice;
	class IDisplayMovieLine;
	struct FMovieSubtitlePicture;

	/** A movie player's picture as the display shows it, made again each time the player shows another. */
	class FMovieDisplay
	{
	public:
		explicit FMovieDisplay(IDisplayDevice& InDevice) : Device(InDevice) {}

		/** Takes the player's latest picture, brought to the display by Filter. */
		WELTALLCORE_API void Follow(const FMoviePlayer& Player, EMovieFilter Filter);

		/** Lets go of the picture: the next movie starts with none. */
		WELTALLCORE_API void Reset();

		/** The picture; none before the player's first. */
		const std::shared_ptr<IDisplayMoviePicture>& Picture() const { return Shown; }

		/** Adds the picture to Frame, its Window on a screen; black before the first. */
		WELTALLCORE_API void Capture(FScreenSize Screen, FScreenRect Window, FDisplayFrame& Frame);

	private:
		IDisplayDevice& Device;
		std::shared_ptr<IDisplayMoviePicture> Shown;
		EMovieFilter ShownFilter = EMovieFilter::Upscaled;
		/** Which of the player's pictures it is. */
		uint32 PictureNumber = 0;
		/** The subtitle line shown with it, kept while the line shows. */
		std::shared_ptr<const FMovieSubtitlePicture> LinePicture;
		std::shared_ptr<IDisplayMovieLine> Line;
		TDisplayPool<FDisplayMovie> Movies;
	};
}
