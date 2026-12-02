#include "Presentation/DrawListBatch.h"

#include "Graphics/TextureRegion.h"

#include <algorithm>
#include <cmath>

namespace Weltall
{
	namespace
	{
		/** Bounds of a primitive whose texels wrap round its page's edge: none (its first texel after its last). */
		constexpr uint32 NoTexelBounds = 0x000000FF;

		float Lerp(float From, float To, float Alpha)
		{
			return From + (To - From) * Alpha;
		}

		/** The texels a primitive names as its own, else those between its corners: its coordinates only ever lie between their least and greatest. */
		uint32 TexelBoundsOf(const FDrawPrimitive& Primitive)
		{
			if (Primitive.Texels)
			{
				const FDrawTexels& Own = *Primitive.Texels;
				return static_cast<uint32>(Own.FirstU) | static_cast<uint32>(Own.FirstV) << 8 | static_cast<uint32>(Own.LastU) << 16 |
					static_cast<uint32>(Own.LastV) << 24;
			}
			float LowU = Primitive.Corners[0].U, LowV = Primitive.Corners[0].V, HighU = LowU, HighV = LowV;
			for (int32 Corner = 1; Corner < Primitive.CornerCount; ++Corner)
			{
				LowU = std::min(LowU, Primitive.Corners[Corner].U);
				LowV = std::min(LowV, Primitive.Corners[Corner].V);
				HighU = std::max(HighU, Primitive.Corners[Corner].U);
				HighV = std::max(HighV, Primitive.Corners[Corner].V);
			}
			if (LowU < 0.0f || LowV < 0.0f || HighU > 256.0f || HighV > 256.0f)
			{
				return NoTexelBounds;
			}
			const auto Byte = [](float Value) { return static_cast<uint32>(std::clamp(Value, 0.0f, 255.0f)); };
			const uint32 FirstU = Byte(std::floor(LowU));
			const uint32 FirstV = Byte(std::floor(LowV));
			const uint32 LastU = std::max(FirstU, Byte(std::ceil(HighU) - 1.0f));
			const uint32 LastV = std::max(FirstV, Byte(std::ceil(HighV) - 1.0f));
			return FirstU | FirstV << 8 | LastU << 16 | LastV << 24;
		}

		/** The whole target on the game screen's scale (left, top, right, bottom): where a primitive spanning the display reaches. */
		struct FDisplayOnScreen
		{
			float Left = 0.0f;
			float Top = 0.0f;
			float Right = 0.0f;
			float Bottom = 0.0f;
		};

		FDrawListVertex MakeVertex(const FDrawPrimitive& Primitive, const FDrawPrimitive* Before, int32 Corner, float Alpha, uint32 Layer,
			uint32 VramTexture, const FDisplayOnScreen& Display, float RightOffset)
		{
			// A flat primitive takes its first corner's color everywhere.
			const auto ColorOf = [Corner](const FDrawPrimitive& Shape) { return Shape.Corners[Shape.bGouraud ? Corner : 0].Color; };
			const FDrawVertex& Now = Primitive.Corners[Corner];
			const FDrawVertex& Then = Before != nullptr ? Before->Corners[Corner] : Now;
			const FDrawColor Color = ColorOf(Primitive);
			const FDrawColor ThenColor = Before != nullptr ? ColorOf(*Before) : Color;
			FDrawListVertex Vertex;
			Vertex.X = Lerp(Then.X, Now.X, Alpha) + RightOffset;
			Vertex.Y = Lerp(Then.Y, Now.Y, Alpha);
			if (Primitive.bSpansDisplay)
			{
				Vertex.X = (Corner & 1) != 0 ? Display.Right : Display.Left;
				Vertex.Y = (Corner & 2) != 0 ? Display.Bottom : Display.Top;
			}
			Vertex.U = Lerp(Then.U, Now.U, Alpha);
			Vertex.V = Lerp(Then.V, Now.V, Alpha);
			Vertex.R = Lerp(ThenColor.R, Color.R, Alpha);
			Vertex.G = Lerp(ThenColor.G, Color.G, Alpha);
			Vertex.B = Lerp(ThenColor.B, Color.B, Alpha);
			Vertex.A = 255.0f;
			const FScreenRect& Clip = Primitive.Clip;
			Vertex.ClipLeft = Clip.X + RightOffset;
			Vertex.ClipTop = Clip.Y;
			Vertex.ClipRight = Clip.X + Clip.Width + RightOffset;
			Vertex.ClipBottom = static_cast<float>(Clip.Y + Clip.Height);
			Vertex.Texture = Layer;
			Vertex.Flags = Primitive.bModulate ? DrawListFlagModulate : 0;
			Vertex.VramTexture = VramTexture;
			Vertex.TexelBounds = TexelBoundsOf(Primitive);
			return Vertex;
		}

		void AddRun(std::vector<FDrawListRun>& Runs, uint32 FirstVertex, uint32 VertexCount, EDrawListPass Pass, EBlendMode Mode, bool bJoinable)
		{
			if (bJoinable && !Runs.empty())
			{
				FDrawListRun& Last = Runs.back();
				if (Last.bJoinable && Last.Pass == Pass && Last.Mode == Mode && Last.FirstVertex + Last.VertexCount == FirstVertex)
				{
					Last.VertexCount += VertexCount;
					return;
				}
			}
			Runs.push_back({FirstVertex, VertexCount, Pass, Mode, bJoinable});
		}

		/** A target's pixel on the game screen's scale, along an axis where the screen's Size pixels start at Min. */
		float ToScreen(int32 Pixel, int32 Min, int32 Size, int32 ScreenSize)
		{
			return static_cast<float>(Pixel - Min) * static_cast<float>(ScreenSize) / static_cast<float>(std::max(Size, 1));
		}

		bool Blends(const FDrawListRun& Run)
		{
			return Run.Pass == EDrawListPass::SemiTransparentTexels || Run.Pass == EDrawListPass::BlendAll;
		}
	}

	EDrawListBlend BlendOf(const FDrawListRun& Run)
	{
		if (!Blends(Run))
		{
			return EDrawListBlend::Replace;
		}
		switch (Run.Mode)
		{
		case EBlendMode::Average:
			return EDrawListBlend::Average;
		case EBlendMode::Subtract:
			return EDrawListBlend::Subtract;
		default:
			return EDrawListBlend::Add;
		}
	}

	float ColorScaleOf(const FDrawListRun& Run)
	{
		return Blends(Run) && Run.Mode == EBlendMode::AddQuarter ? 0.25f : 1.0f;
	}

	float OutputAlphaOf(const FDrawListRun& Run)
	{
		return Blends(Run) && Run.Mode == EBlendMode::Average ? 0.5f : 1.0f;
	}

	void BuildDrawListBatch(const FDrawListFrame& Frame, const FDrawListTarget& Target, const IDrawListLayers* Layers, FDrawListBatch& Out)
	{
		Out.Vertices.clear();
		Out.Runs.clear();
		if (Frame.Latest == nullptr)
		{
			return;
		}
		const std::vector<FDrawPrimitive>& Primitives = Frame.Latest->Primitives;
		const std::size_t First = std::min(Frame.First, Primitives.size());
		const std::size_t End = std::min(Frame.End, Primitives.size());
		std::size_t Capacity = 0;
		for (std::size_t Index = First; Index < End; ++Index)
		{
			Capacity += Primitives[Index].CornerCount == 4 ? 6 : 3;
		}
		Out.Vertices.reserve(Capacity);
		const FDisplayRect& Rect = Target.ScreenRect;
		const FDisplayOnScreen Display{ToScreen(0, Rect.X, Rect.Width, Target.Screen.Width), ToScreen(0, Rect.Y, Rect.Height, Target.Screen.Height),
			ToScreen(Target.Width, Rect.X, Rect.Width, Target.Screen.Width), ToScreen(Target.Height, Rect.Y, Rect.Height, Target.Screen.Height)};
		const float RightOffset = ToScreen(Frame.RightShift, 0, Rect.Width, Target.Screen.Width);
		for (std::size_t Index = First; Index < End; ++Index)
		{
			const FDrawPrimitive& Primitive = Primitives[Index];
			if (Frame.bHideRightAnchored && Primitive.bAnchorRight)
			{
				continue;
			}
			uint32 Layer = DrawListNoTexture;
			uint32 VramTexture = 0;
			if (Primitive.Texture && Layers == nullptr)
			{
				Layer = 0;
				VramTexture = PackTextureView(Primitive.Texture->Page, Primitive.Texture->Clut);
			}
			else if (Primitive.Texture)
			{
				Layer = Layers->LayerOf(*Primitive.Texture);
				if (Layer == DrawListNoTexture)
				{
					continue;
				}
			}
			const FDrawPrimitive* Before = nullptr;
			if (Frame.Previous != nullptr && Frame.Matches != nullptr && Index < Frame.Matches->size() && (*Frame.Matches)[Index] >= 0)
			{
				Before = &Frame.Previous->Primitives[static_cast<std::size_t>((*Frame.Matches)[Index])];
			}
			// The GPU draws a four-point polygon as the triangles (0, 1, 2) and (1, 2, 3).
			constexpr int32 Triangles[2][3] = {{0, 1, 2}, {1, 2, 3}};
			const uint32 FirstVertex = static_cast<uint32>(Out.Vertices.size());
			const float Offset = Primitive.bAnchorRight ? RightOffset : 0.0f;
			for (int32 Triangle = 0; Triangle < (Primitive.CornerCount == 4 ? 2 : 1); ++Triangle)
			{
				for (const int32 Corner : Triangles[Triangle])
				{
					Out.Vertices.push_back(MakeVertex(Primitive, Before, Corner, Frame.Alpha, Layer, VramTexture, Display, Offset));
				}
			}
			const uint32 Count = static_cast<uint32>(Out.Vertices.size()) - FirstVertex;
			if (Primitive.Blend == EDrawBlend::Opaque)
			{
				AddRun(Out.Runs, FirstVertex, Count, EDrawListPass::Opaque, EBlendMode::Average, true);
			}
			else if (Primitive.Texture && Primitive.Blend == EDrawBlend::SemiTransparentAll)
			{
				AddRun(Out.Runs, FirstVertex, Count, EDrawListPass::BlendAll, Primitive.Texture->Page.Blend, true);
			}
			else if (Primitive.Texture)
			{
				AddRun(Out.Runs, FirstVertex, Count, EDrawListPass::PlainTexels, Primitive.Texture->Page.Blend, false);
				AddRun(Out.Runs, FirstVertex, Count, EDrawListPass::SemiTransparentTexels, Primitive.Texture->Page.Blend, false);
			}
			else
			{
				AddRun(Out.Runs, FirstVertex, Count, EDrawListPass::BlendAll, Primitive.UntexturedBlend, true);
			}
		}
	}

	FDisplayRect DrawListRows(const FDrawListTarget& Target)
	{
		const int32 Top = std::clamp(Target.ScreenRect.Y, 0, Target.Height);
		const int32 Bottom = std::clamp(Target.ScreenRect.Y + Target.ScreenRect.Height, 0, Target.Height);
		return {0, Top, Target.Width, Bottom - Top};
	}
}
