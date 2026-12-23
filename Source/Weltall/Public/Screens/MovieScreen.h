#pragma once

#include "CoreMinimal.h"
#include "Display/MovieDisplay.h"
#include "Input/PadLatch.h"
#include "Media/MoviePlayer.h"
#include "Screens/GameScreen.h"
#include "Timing/TickClock.h"

class FDisplayScreenFrames;
class FGameDisplayDevice;

namespace Weltall
{
	class FGameSoundSystem;
	class FIso9660;
}

/** A movie on its own, on the Movie program's display (Weltall::FMovieProgram). */
class WELTALL_API FMovieScreen final : public IGameScreen
{
public:

	/**
	 * Movie Number of a disc played to EndFrame, its sound into the game's, its pictures brought to the
	 * display by Filter, with the disc's own subtitles when it is the undub's; the disc and the sound must
	 * outlive the screen. Null when the disc has no such movie.
	 */
	static TSharedPtr<FMovieScreen> Open(const Weltall::FIso9660& Disc, int32 Number, uint32 EndFrame, bool bSkippable, Weltall::FGameSoundSystem& Sound,
		Weltall::EMovieFilter Filter);

	FMovieScreen(const Weltall::FCdImage& Image, Weltall::FMovieLocation Location, uint32 EndFrame, bool bSkippable, Weltall::FGameSoundSystem& Sound,
		Weltall::EMovieFilter InFilter, std::optional<Weltall::FMovieSubtitles> Subtitles = std::nullopt);
	virtual ~FMovieScreen() override;

	virtual void Update(double DeltaSeconds, Weltall::FPadState Held) override;
	virtual TSharedRef<const IScreenFrame> CaptureFrame() const override;

	bool IsFinished() const { return Player.IsFinished(); }

private:
	Weltall::FMoviePlayer Player;
	Weltall::FTickClock Vblanks;
	Weltall::FPadLatch Latch;
	TUniquePtr<FGameDisplayDevice> Device;
	mutable Weltall::FMovieDisplay Picture;
	TUniquePtr<FDisplayScreenFrames> Frames;
	Weltall::EMovieFilter Filter;
};
