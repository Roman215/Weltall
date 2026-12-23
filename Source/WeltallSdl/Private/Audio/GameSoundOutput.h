#pragma once

#include <memory>

namespace SdlKit
{
	class FSoundOutput;
}

namespace Weltall
{
	class FGameSoundSession;
	class FIso9660;
	class FUnheardGameSound;
}

namespace Weltall::Sdl
{

	/** The game's sound and what it is heard through; without an audio device it is made and dropped as time passes, so its songs and effects run on. */
	class FGameSoundOutput
	{
	public:
		FGameSoundOutput();
		~FGameSoundOutput();

		/** The sound of Disc (which must outlive it) started afresh, as the console's start-up does; null, logged, when it cannot be read. */
		FGameSoundSession* Start(const FIso9660& Disc);

		/**
		 * A display frame of Seconds: the sound held where it is, nothing made or heard, or going on, heard by nobody where
		 * bMuted.
		 */
		void Advance(double Seconds, bool bHeld, bool bMuted);

	private:
		std::unique_ptr<FGameSoundSession> Session;
		std::unique_ptr<SdlKit::FSoundOutput> Output;
		std::unique_ptr<FUnheardGameSound> Unheard;
		bool bHeldNow = false;
		bool bMutedNow = false;
	};
}
