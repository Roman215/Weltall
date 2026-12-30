#include "Scene/SpriteFrameDraw.h"

#include "Graphics/SpriteFramePictures.h"
#include "Graphics/TextureRegion.h"

#include <algorithm>
#include <array>
#include <functional>

namespace Weltall
{
	namespace
	{
		/** The largest picture drawn, in pixels. */
		constexpr int64 MostPicturePixels = 4096LL * 4096;

		/** Whether the quad shows the whole of a sprite's cell. */
		bool IsWholePart(const FSpriteQuad& Quad)
		{
			return Quad.CellV1 > Quad.CellV0 && std::min(Quad.V0, Quad.V1) == Quad.CellV0 && std::max(Quad.V0, Quad.V1) == Quad.CellV1;
		}

		/** How the quad blends; none where it is opaque. */
		std::optional<EBlendMode> BlendOf(const FSpriteQuad& Quad)
		{
			constexpr uint32 SemiTransparent = 1u << 25;
			return (Quad.ColorCode & SemiTransparent) != 0 ? std::optional(FTexturePage::FromPortAttribute(Quad.TexturePage).Blend) : std::nullopt;
		}

		/** Leaves Corners, those of a picture upright in its sprite's space, only what lies on the cut's side; the shares of the picture's rows that are left. None where it is turned. */
		std::optional<std::array<float, 2>> CutPicture(const FSpriteCut& Cut, FSpriteCorners& Corners)
		{
			const float Top = Corners[0][1];
			const float Bottom = Corners[2][1];
			if (Top != Corners[1][1] || Bottom != Corners[3][1] || Top == Bottom)
			{
				return std::nullopt;
			}
			const float Line = std::clamp((Cut.Line - Top) / (Bottom - Top), 0.0f, 1.0f);
			// A picture drawn upside down has its first row lowest.
			const std::array<float, 2> Rows = Cut.bAbove == (Top < Bottom) ? std::array<float, 2>{0.0f, Line} : std::array<float, 2>{Line, 1.0f};
			for (std::size_t Corner = 0; Corner < Corners.size(); ++Corner)
			{
				Corners[Corner][1] = Top + (Bottom - Top) * Rows[Corner / 2];
			}
			return Rows;
		}
	}

	FSpriteFrameDrawer::FSpriteFrameDrawer(FFieldSceneDraw& InDraw, IScenePictures* InPacks, const FVram* SpriteVram)
		: Draw(InDraw), Packs(InPacks != nullptr && SpriteVram != nullptr && InPacks->HasSpriteFrames() ? InPacks : nullptr), Vram(SpriteVram)
	{
	}

	void FSpriteFrameDrawer::AddPart(uint32 Sprite, const FSpriteQuad& Quad, int32 Cell)
	{
		if (Packs == nullptr) return;
		FSpriteParts& Taken = Sprites[Sprite];
		Taken.Parts.push_back({&Quad, Draw.DynamicCorners.size() - QuadCorners, Draw.DynamicPolygons.size() - 1, Cell});
		Taken.bWhole = Taken.bWhole && IsWholePart(Quad);
		Taken.bAlike = Taken.bAlike && BlendOf(Quad) == BlendOf(*Taken.Parts.front().Quad);
	}

	void FSpriteFrameDrawer::SetCut(uint32 Sprite, const FSpriteCut& Cut)
	{
		if (Packs != nullptr)
		{
			Sprites[Sprite].Cut = Cut;
		}
	}

	void FSpriteFrameDrawer::Finish()
	{
		if (Sprites.empty()) return;
		const uint64 Started = Packs->DecodesStarted();
		std::vector<const FSpriteParts*> Waiting;
		for (const auto& [Number, Sprite] : Sprites)
		{
			if (Sprite.HasFrame() && Place(Sprite)) Waiting.push_back(&Sprite);
		}
		if (Packs->DecodesStarted() != Started)
		{
			Packs->WaitForSpriteFrames();
			for (const FSpriteParts* Sprite : Waiting) Place(*Sprite);
		}
		// The cells of the parts no longer drawn from VRAM, marked as their pictures were placed.
		std::erase_if(Draw.SpriteCells, [](const FTextureRegion& Cell) { return Cell.Width == 0; });
	}

	bool FSpriteFrameDrawer::Place(const FSpriteParts& Sprite)
	{
		// In the game's own order, whatever order they are drawn in: the frame is measured from its first part.
		std::vector<const FPart*> Parts;
		std::vector<const FSpriteQuad*> Quads;
		if (Sprite.Cut)
		{
			for (const FSpriteQuad& Quad : Sprite.Cut->Uncut) Quads.push_back(&Quad);
		}
		else
		{
			for (const FPart& Part : Sprite.Parts) Parts.push_back(&Part);
			std::ranges::sort(Parts, std::ranges::less(), &FPart::Quad);
			for (const FPart* Part : Parts) Quads.push_back(Part->Quad);
		}
		if (Quads.empty()) return false;
		const FSpriteFrameLookup Found = Packs->FindSpriteFrame(*Vram, Quads, MostPicturePixels);
		if (!Found.Image) return Found.bPending;
		if (Found.Cuts.empty())
		{
			PlaceWhole(Sprite, Found, Quads.front()->Matrix);
		}
		else if (!Sprite.Cut)
		{
			PlaceCuts(Parts, Found);
		}
		return false;
	}

	void FSpriteFrameDrawer::PlaceWhole(const FSpriteParts& Sprite, const FSpriteFrameLookup& Found, const FGteMatrix& Space)
	{
		FSpriteCorners Corners = Found.Corners;
		std::array<float, 2> Rows{0.0f, 1.0f};
		if (Sprite.Cut)
		{
			const auto Left = CutPicture(*Sprite.Cut, Corners);
			if (!Left) return;
			Rows = *Left;
		}
		// Any part tells where the space lies as drawn; one of the first part's own matrix does without rounding.
		const FPart* Known = nullptr;
		std::optional<FSpriteCorners> Shares;
		for (const bool bOwn : {true, false})
		{
			for (const FPart& Part : Sprite.Parts)
			{
				if (Shares || (Part.Quad->Matrix == Space) != bOwn) continue;
				const std::optional<FSpriteCorners> Lies = SpritePartCorners(Space, *Part.Quad);
				Shares = Lies ? SharesOfSpritePart(*Lies, Corners) : std::nullopt;
				Known = &Part;
			}
		}
		if (!Shares) return;
		// The part's corners as drawn: its first triangle's three are its corners 0, 1 and 2.
		const FFieldSceneCorner* const Lies = &Draw.DynamicCorners[Known->FirstCorner];
		const FFloat3 Origin = Lies[0].Position;
		const FFloat3 Across = Lies[1].Position - Origin;
		const FFloat3 Down = Lies[2].Position - Origin;
		const FPart& First = Sprite.Parts.front();
		for (const FPart& Part : Sprite.Parts)
		{
			if (&Part != &First) Hide(Part);
		}
		for (uint32 At = 0; At < QuadCorners; ++At)
		{
			const std::size_t Corner = static_cast<std::size_t>(QuadTriangleCorners[At]);
			FFieldSceneCorner& Drawn = Draw.DynamicCorners[First.FirstCorner + At];
			Drawn.Position = Origin + Across * (*Shares)[Corner][0] + Down * (*Shares)[Corner][1];
			Drawn.TexCoord = FFloat2((Corner & 1) != 0 ? static_cast<float>(Found.Width) : 0.0f, static_cast<float>(Found.Height) * Rows[Corner / 2]);
		}
		if (First.Cell != NoIndex) Draw.SpriteCells[static_cast<std::size_t>(First.Cell)].Width = 0;
		FFieldScenePolygonState& State = Draw.DynamicPolygons[First.Polygon];
		State.Texture = Found.View;
		State.TexelMin = 0;
		State.TexelMax = static_cast<uint32>(Found.Width - 1) | static_cast<uint32>(Found.Height - 1) << 8;
		Show(Found);
	}

	void FSpriteFrameDrawer::PlaceCuts(std::span<const FPart* const> Parts, const FSpriteFrameLookup& Found)
	{
		for (std::size_t Number = 0; Number < Parts.size(); ++Number)
		{
			const FPart& Part = *Parts[Number];
			const FSpriteCorners& Cut = Found.Cuts[Number];
			const std::array<int32, 4> Edges{std::max(0, static_cast<int32>(std::min(Cut[0][0], Cut[1][0]))), std::max(0, static_cast<int32>(std::min(Cut[0][1], Cut[2][1]))),
				std::min(Found.Width, static_cast<int32>(std::max(Cut[0][0], Cut[1][0]))), std::min(Found.Height, static_cast<int32>(std::max(Cut[0][1], Cut[2][1])))};
			if (Edges[2] <= Edges[0] || Edges[3] <= Edges[1])
			{
				Hide(Part);
				continue;
			}
			for (uint32 At = 0; At < QuadCorners; ++At)
			{
				const std::array<float, 2>& Pixel = Cut[static_cast<std::size_t>(QuadTriangleCorners[At])];
				Draw.DynamicCorners[Part.FirstCorner + At].TexCoord = FFloat2(Pixel[0], Pixel[1]);
			}
			if (Part.Cell != NoIndex) Draw.SpriteCells[static_cast<std::size_t>(Part.Cell)].Width = 0;
			FFieldScenePolygonState& State = Draw.DynamicPolygons[Part.Polygon];
			State.Texture = Found.View;
			State.TexelMin = static_cast<uint32>(Edges[0]) | static_cast<uint32>(Edges[1]) << 8;
			State.TexelMax = static_cast<uint32>(Edges[2] - 1) | static_cast<uint32>(Edges[3] - 1) << 8;
		}
		Show(Found);
	}

	void FSpriteFrameDrawer::Show(const FSpriteFrameLookup& Found)
	{
		const FTextureRegion Region{Found.View, 0, 0, static_cast<uint16>(Found.Width), static_cast<uint16>(Found.Height)};
		const bool bKnown = std::any_of(Draw.Pictures.begin(), Draw.Pictures.end(), [&Region](const FDrawnPicture& Picture) { return Picture.Region == Region; });
		if (!bKnown) Draw.Pictures.push_back({Region, Found.Image});
	}

	void FSpriteFrameDrawer::Hide(const FPart& Part)
	{
		if (Part.Cell != NoIndex) Draw.SpriteCells[static_cast<std::size_t>(Part.Cell)].Width = 0;
		const FFloat3 Origin = Draw.DynamicCorners[Part.FirstCorner].Position;
		for (uint32 At = 0; At < QuadCorners; ++At) Draw.DynamicCorners[Part.FirstCorner + At].Position = Origin;
		Draw.DynamicPolygons[Part.Polygon].Texture = NoTextureView;
	}
}
