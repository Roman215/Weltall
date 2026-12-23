#pragma once

#include "Game/GameRun.h"
#include "Input/PadState.h"
#include "Sound/GameSoundSession.h"
#include "Sound/UnheardGameSound.h"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Weltall
{
	class FFieldProgram;
	class FIso9660;
}

namespace Weltall::Testing
{
	/** The game as a frontend runs it, display frame by display frame at 60 Hz: what its drawing is told, counted, and the host's lines. */
	struct FPlayedRun : IGameRunView
	{
		static constexpr double DisplaySeconds = 1.0 / 60.0;

		explicit FPlayedRun(const FIso9660& Disc, const FPlayerSettings& Settings = {});

		void StartConsole() override { ++Consoles; }
		void Follow(bool bNewProgram) override;

		/** Display frames with Held down. */
		void Play(int32 DisplayFrames, FPadState Held = {});

		/** The field, which must be the program running. */
		FFieldProgram& Field();

		bool Told(EReport Kind, std::string_view Words) const;

		int32 Consoles = 0;
		int32 Frames = 0;
		int32 NewPrograms = 0;
		std::vector<std::pair<EReport, std::string>> Lines;
		std::unique_ptr<FGameSoundSession> Sound;
		std::unique_ptr<FUnheardGameSound> Unheard;
		std::unique_ptr<FGameRun> Run;
	};
}
