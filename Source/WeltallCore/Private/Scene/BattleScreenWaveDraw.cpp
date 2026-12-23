#include "Scene/BattleScreenWaveDraw.h"

#include <algorithm>

namespace Weltall
{
	FBattleScreenWaveDraw BattleScreenWaveDraw(const FBattleScreenWave& Wave, float Alpha)
	{
		FBattleScreenWaveDraw Draw;
		Draw.bBlack = Wave.IsBlack();
		const float Blanks = static_cast<float>(Wave.BlanksPassed() - 2) + std::clamp(Alpha, 0.0f, 1.0f);
		Draw.Position = std::clamp(Blanks * 0.5f, 0.0f, static_cast<float>(FBattleScreenWave::FrameCount));
		return Draw;
	}

	FBattleScreenWaveFrames::FBattleScreenWaveFrames()
	{
		Mesh.Create(EBattleScreenMesh::ScreenWave);
	}

	void FBattleScreenWaveFrames::Restart()
	{
		Mesh.Create(EBattleScreenMesh::ScreenWave);
		Triangles.Reset();
	}

	const FBattleTransitionDraw& FBattleScreenWaveFrames::Take(int32 Frame, float Along)
	{
		while (Mesh.Steps() < Frame)
		{
			Mesh.Step((Mesh.Steps() + 1) & 1);
		}
		Triangles.Build(Mesh, Frame & 1, Frame, Along, Taken);
		return Taken;
	}
}
