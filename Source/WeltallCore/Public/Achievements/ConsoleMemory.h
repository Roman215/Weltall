#pragma once

#include "Foundation/Types.h"
#include "Input/PadState.h"

#include <array>
#include <bitset>
#include <span>
#include <type_traits>
#include <vector>

namespace Weltall
{
	class FBattleGameProgram;
	class FBattlingGameProgram;
	class FFieldProgram;
	class FGameLoop;
	class FGameSession;
	class FGameState;
	struct FBattleContext;

	/**
	 * The console's memory as the game's achievements read it: what the original holds, at the addresses it holds it, of
	 * everything their conditions look at. It is written anew after each frame of the game from what the port's own
	 * programs keep. An address nothing is known of has no answer, so an achievement asking for one is left out rather
	 * than judged by a guess; one of a program that does not run reads 0.
	 */
	class FConsoleMemory
	{
	public:
		static constexpr uint32 Size = 0x200000;

		WELTALLCORE_API FConsoleMemory();

		/** The console started, or started again: nothing of the game before is left. */
		WELTALLCORE_API void StartConsole();

		/** The game ran a frame. */
		WELTALLCORE_API void Follow(const FGameLoop& Loop, const FGameSession& Session);

		/** One of the frame's vertical blanks, with Held down on the first controller. */
		WELTALLCORE_API void Vblank(FPadState Held);

		/** The bytes from Address on; how many of them there are before one nothing is known of. */
		WELTALLCORE_API uint32 Read(uint32 Address, std::span<uint8> Bytes) const;

	private:
		template <typename T>
		void Write(uint32 Address, T Value)
		{
			static_assert(std::is_integral_v<T>);
			for (std::size_t Byte = 0; Byte < sizeof(T); ++Byte)
			{
				Memory[Address + Byte] = static_cast<uint8>(static_cast<std::make_unsigned_t<T>>(Value) >> (8 * Byte));
				Known.set(Address + Byte);
			}
		}

		void WriteState(const FGameState& Game);
		void WriteSong(int32 Song);
		void WriteParty(const std::array<uint8, 3>& Characters);
		void WriteField(const FFieldProgram& Field);
		/** The low byte of the leader's animation, where the running map keeps it on the maps that are climbed. */
		void WriteLeaderAnimation(int32 Map, uint8 Animation);
		void WriteBattle(const FBattleGameProgram& Program);
		void WriteBattlers(const FBattleContext& Context);
		/** The party as the battle has it where that is not the story's order: whom each of its slots holds, and who rides. */
		void WriteBattleParty(const FBattleContext& Context, const FGameState& Game);
		void WriteBattling(const FBattlingGameProgram& Program);

		std::vector<uint8> Memory;
		std::bitset<Size> Known;
		/** The loop's count of programs run at the last frame followed, and whether that was a battle under way. */
		int32 ProgramRuns = 0;
		bool bInBattle = false;
		/** The battle's end as last followed. */
		uint8 EndSeen = 0;
		int32 MapWord = 0;
		int32 Song = -1;
		uint8 WindowClosing = 0;
		uint32 Vblanks = 0;
	};
}
