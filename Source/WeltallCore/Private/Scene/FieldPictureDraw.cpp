#include "Scene/FieldPictureDraw.h"

namespace Weltall
{
	FFieldPictureDraw PictureOver(const FDisplayRect& Area, float Scale)
	{
		static constexpr FFloat4 Quad[] = {{-1.0f, -1.0f, 0.0f, 0.0f}, {1.0f, -1.0f, 1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f, 1.0f},
			{1.0f, -1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {-1.0f, 1.0f, 0.0f, 1.0f}};
		const FFloat2 Half(static_cast<float>(Area.Width) * 0.5f, static_cast<float>(Area.Height) * 0.5f);
		FFieldPictureDraw Draw;
		Draw.Vertices = Quad;
		Draw.Placement = {Half.X * Scale, Half.Y * Scale, static_cast<float>(Area.X) + Half.X, static_cast<float>(Area.Y) + Half.Y};
		Draw.bScissor = true;
		Draw.Scissor = Area;
		return Draw;
	}
}
