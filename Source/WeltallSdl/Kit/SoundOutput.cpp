#include "Kit/SoundOutput.h"

#include <algorithm>

namespace SdlKit
{
	std::unique_ptr<FSoundOutput> FSoundOutput::Open(int SampleRate, FRender Render)
	{
		std::unique_ptr<FSoundOutput> Output(new FSoundOutput(std::move(Render)));
		const SDL_AudioSpec Spec{SDL_AUDIO_S16, 2, SampleRate};
		Output->Stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &Spec, &FSoundOutput::Feed, Output.get());
		if (Output->Stream == nullptr)
		{
			return nullptr;
		}
		// A sample made waits on average half a chunk, then the device's buffer and the one it plays from.
		SDL_AudioSpec DeviceSpec{};
		int DeviceSamples = 0;
		if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(Output->Stream), &DeviceSpec, &DeviceSamples) && DeviceSpec.freq > 0)
		{
			Output->LatencySamples = static_cast<Uint32>(2 * static_cast<std::int64_t>(DeviceSamples) * SampleRate / DeviceSpec.freq + ChunkSamples / 2);
		}
		return Output;
	}

	FSoundOutput::~FSoundOutput()
	{
		// Destroying the stream waits for its callback to return, so the sound outlives every use of it.
		SDL_DestroyAudioStream(Stream);
	}

	void FSoundOutput::SetHeld(bool bHeld)
	{
		if (bHeld)
		{
			SDL_PauseAudioStreamDevice(Stream);
		}
		else
		{
			SDL_ResumeAudioStreamDevice(Stream);
		}
	}

	void FSoundOutput::SetMuted(bool bMuted)
	{
		SDL_SetAudioStreamGain(Stream, bMuted ? 0.0f : 1.0f);
	}

	void SDLCALL FSoundOutput::Feed(void* Output, SDL_AudioStream* Stream, int Wanted, int)
	{
		FSoundOutput& Self = *static_cast<FSoundOutput*>(Output);
		constexpr int SampleBytes = 2 * static_cast<int>(sizeof(std::int16_t));
		for (int Samples = Wanted / SampleBytes; Samples > 0;)
		{
			const int Made = std::min(Samples, ChunkSamples);
			const std::span<std::int16_t> Filled(Self.Chunk.data(), static_cast<std::size_t>(Made) * 2);
			Self.Render(Filled);
			SDL_PutAudioStreamData(Stream, Filled.data(), Made * SampleBytes);
			Samples -= Made;
		}
	}
}
