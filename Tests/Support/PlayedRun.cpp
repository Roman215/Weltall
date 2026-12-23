#include "Support/PlayedRun.h"

#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Media/Iso9660.h"
#include "Story/StoryPacks.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

namespace Weltall::Testing
{
	FPlayedRun::FPlayedRun(const FIso9660& Disc, const FPlayerSettings& Settings)
	{
		FGameRunSetup Setup;
		Setup.Disc = &Disc;
		Setup.Settings = Settings;
		Setup.StartSound = [this, &Disc]() -> FGameSoundSession*
		{
			Unheard.reset();
			auto Started = FGameSoundSession::Start(Disc);
			Sound = Started ? std::move(*Started) : nullptr;
			Unheard = Sound ? std::make_unique<FUnheardGameSound>(*Sound->Sound()) : nullptr;
			return Sound.get();
		};
		Setup.ReadStory = []() -> TResult<FStoryPacks> { return FStoryPacks(); };
		Setup.Report = [this](EReport Kind, const std::string& Line) { Lines.emplace_back(Kind, Line); };
		Run = std::make_unique<FGameRun>(std::move(Setup), *this);
	}

	void FPlayedRun::Follow(bool bNewProgram)
	{
		++Frames;
		NewPrograms += bNewProgram ? 1 : 0;
	}

	void FPlayedRun::Play(int32 DisplayFrames, FPadState Held)
	{
		for (int32 Frame = 0; Frame < DisplayFrames; ++Frame)
		{
			Run->Update(DisplaySeconds, Held);
			Unheard->Advance(DisplaySeconds);
		}
	}

	FFieldProgram& FPlayedRun::Field()
	{
		FFieldProgram* Program = Run->Loop()->Field();
		REQUIRE(Program != nullptr);
		return *Program;
	}

	bool FPlayedRun::Told(EReport Kind, std::string_view Words) const
	{
		return std::any_of(Lines.begin(), Lines.end(), [&](const auto& Line) { return Line.first == Kind && Line.second.find(Words) != std::string::npos; });
	}
}
