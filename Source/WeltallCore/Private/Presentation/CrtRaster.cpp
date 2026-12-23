#include "Presentation/CrtRaster.h"

#include <algorithm>
#include <cmath>

namespace Weltall
{
	namespace
	{
		/** The fewest display pixels in which a triad shows its three colours. */
		constexpr int32 LeastMaskPitch = 3;
		/** What rounding may leave of a margin that is none. */
		constexpr double NoMargin = 1.0e-8;
	}

	std::optional<FCrtRaster> CrtRaster(const FPictureArea& Composed, int32 Width, int32 Height, const FCrtParameters& Look, FScreenSize Screen)
	{
		const double Pitch = Composed.Layout(Screen).Scale();
		if (Pitch <= 0.0 || Width <= 0 || Height <= 0)
		{
			return std::nullopt;
		}
		const int32 SourceHeight = Composed.Rect.Height;
		const double InactiveRows = 0.5 * (SourceHeight / Pitch - Screen.Height);
		const int32 MarginLines = static_cast<int32>(std::ceil(std::max(0.0, InactiveRows - NoMargin)));
		FCrtRaster Raster;
		Raster.LineCount = Screen.Height + 2 * MarginLines;
		Raster.SourceLinePitch = static_cast<float>(Pitch);
		Raster.FirstSourceLineTop = static_cast<float>(0.5 * (SourceHeight - Raster.LineCount * Pitch));
		const float DownScale = static_cast<float>(Height) / static_cast<float>(SourceHeight);
		Raster.LinePitch = Raster.SourceLinePitch * DownScale;
		Raster.FirstLineTop = Raster.FirstSourceLineTop * DownScale;
		Raster.GlowWidth = static_cast<int32>(std::ceil(Composed.Rect.Width / Pitch));
		// The triads keep their share of the picture at any size it leaves room for them.
		Raster.MaskPitch = std::max(LeastMaskPitch, static_cast<int32>(std::floor(static_cast<float>(Height) / Look.TriadsPerHeight + 0.5f)));
		return Raster;
	}
}
