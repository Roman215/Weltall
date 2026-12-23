#pragma once

#include <SDL3/SDL_audio.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>

namespace SdlKit
{
	/**
	 * A stereo sound heard through the platform's default playback device: SDL's audio thread pulls the samples as the device
	 * wants them, a short chunk at a time.
	 */
	class FSoundOutput
	{
	public:
		/** Fills Samples, left and right in turn, with the sound that comes next; on SDL's audio thread. */
		using FRender = std::function<void(std::span<std::int16_t> Samples)>;

		/** Held until SetHeld lets it go. Null where there is no device to play through (SDL_GetError says why). */
		static std::unique_ptr<FSoundOutput> Open(int SampleRate, FRender Render);

		~FSoundOutput();
		FSoundOutput(const FSoundOutput&) = delete;
		FSoundOutput& operator=(const FSoundOutput&) = delete;

		/** How many samples pass, on average, from one's making to its being heard, besides the device's own latency; 0 where SDL cannot tell. */
		Uint32 Latency() const { return LatencySamples; }

		/** Silent and still while held. */
		void SetHeld(bool bHeld);
		/** Unheard while it goes on. */
		void SetMuted(bool bMuted);

	private:
		/** The samples made at a time: few, so a sound waits little before it is heard. */
		static constexpr int ChunkSamples = 256;

		explicit FSoundOutput(FRender InRender) : Render(std::move(InRender)) {}

		static void SDLCALL Feed(void* Output, SDL_AudioStream* Stream, int Wanted, int Total);

		FRender Render;
		SDL_AudioStream* Stream = nullptr;
		Uint32 LatencySamples = 0;
		std::array<std::int16_t, ChunkSamples * 2> Chunk{};
	};
}
