#include "Audio/GameSoundOutput.h"

#include "Kit/SoundOutput.h"
#include "Sound/GameSoundSession.h"
#include "Sound/UnheardGameSound.h"

#include <SDL3/SDL_log.h>

namespace Weltall::Sdl
{
	FGameSoundOutput::FGameSoundOutput() = default;

	FGameSoundOutput::~FGameSoundOutput() = default;

	FGameSoundSession* FGameSoundOutput::Start(const FIso9660& Disc)
	{
		Unheard.reset();
		Output.reset();
		Session.reset();
		auto Started = FGameSoundSession::Start(Disc);
		if (!Started)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game's sound cannot start: %s", Started.Error().Message.c_str());
			return nullptr;
		}
		Session = std::move(*Started);
		Output = SdlKit::FSoundOutput::Open(IGameSound::SampleRate, [Sound = Session->Sound()](std::span<int16> Samples) { Sound->Render(Samples); });
		if (Output)
		{
			if (const uint32 Latency = Output->Latency(); Latency != 0)
			{
				Session->Sound()->SetHeard(Latency);
				SDL_Log("The game's sound is heard %u ms after it is made, besides the device's own latency", Latency * 1000 / IGameSound::SampleRate);
			}
			Output->SetHeld(bHeldNow);
			Output->SetMuted(bMutedNow);
		}
		else
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The game's sound runs unheard: %s", SDL_GetError());
			Unheard = std::make_unique<FUnheardGameSound>(*Session->Sound());
		}
		return Session.get();
	}

	void FGameSoundOutput::Advance(double Seconds, bool bHeld, bool bMuted)
	{
		if (Output && bHeld != bHeldNow)
		{
			Output->SetHeld(bHeld);
		}
		if (Output && bMuted != bMutedNow)
		{
			Output->SetMuted(bMuted);
		}
		bHeldNow = bHeld;
		bMutedNow = bMuted;
		if (Unheard && !bHeld)
		{
			Unheard->Advance(Seconds);
		}
	}
}
