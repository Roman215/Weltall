#include "Display/MovieDisplay.h"

#include "Display/DisplayDevice.h"
#include "Graphics/Mdec.h"
#include "Media/MoviePlayer.h"
#include "Media/MovieSubtitles.h"

namespace Weltall
{
	void FMovieDisplay::Follow(const FMoviePlayer& Player, EMovieFilter Filter)
	{
		const std::shared_ptr<const FMdecPicture> Picture = Player.Picture();
		if (!Picture || (Shown && Player.PictureNumber() == PictureNumber && ShownFilter == Filter))
		{
			return;
		}
		PictureNumber = Player.PictureNumber();
		ShownFilter = Filter;
		if (Player.Subtitle() != LinePicture)
		{
			LinePicture = Player.Subtitle();
			Line = LinePicture ? Device.MakeMovieLine(*LinePicture, Picture->Width, Picture->Height) : nullptr;
		}
		Shown = Device.MakeMoviePicture(Picture, Filter, Line);
	}

	void FMovieDisplay::Reset()
	{
		Shown.reset();
		PictureNumber = 0;
		LinePicture.reset();
		Line.reset();
	}

	void FMovieDisplay::Capture(FScreenSize Screen, FScreenRect Window, FDisplayFrame& Frame)
	{
		const std::shared_ptr<FDisplayMovie> Movie = Movies.Take();
		Movie->Screen = Screen;
		Movie->Window = Window;
		Movie->Picture = Shown;
		Frame.Screen = Screen;
		Frame.Layers.emplace_back(Movie);
	}
}
