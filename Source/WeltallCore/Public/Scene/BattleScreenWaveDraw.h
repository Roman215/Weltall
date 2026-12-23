#pragma once

#include "Battle/Show/BattleShowScreenWave.h"
#include "Scene/BattleTransitionDraw.h"

namespace Weltall
{
	/** Where a displayed frame of the screen wave stands: in its frames, between two, or black once it has cleared the screen. */
	struct FBattleScreenWaveDraw
	{
		/** Frame n is the wave's latest from its 2n-th vertical blank; shown from a blank later, so that it moves at every blank. */
		float Position = 0.0f;
		bool bBlack = false;
	};

	/** The wave's place between its last vertical blank and its next, Alpha of the way. */
	WELTALLCORE_API FBattleScreenWaveDraw BattleScreenWaveDraw(const FBattleScreenWave& Wave, float Alpha);

	/** The triangles of the wave's frames, one after another from the first: its mesh stepped as the wave steps it. */
	class FBattleScreenWaveFrames
	{
	public:
		WELTALLCORE_API FBattleScreenWaveFrames();

		/** From the first frame again. */
		WELTALLCORE_API void Restart();
		/** The triangles of a frame, Along of the way from those of the frame before; none earlier than the last one taken. */
		WELTALLCORE_API const FBattleTransitionDraw& Take(int32 Frame, float Along);

	private:
		FBattleScreenMesh Mesh;
		FBattleTransitionDrawBuilder Triangles;
		FBattleTransitionDraw Taken;
	};
}
