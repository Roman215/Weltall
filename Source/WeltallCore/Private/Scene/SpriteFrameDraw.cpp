#include "Scene/SpriteFrameDraw.h"

#include "Graphics/SpriteFramePictures.h"
#include "Graphics/TextureRegion.h"

#include <algorithm>

namespace Weltall
{
	namespace
	{
		constexpr uint32 SemiTransparentPart = 1u << 25;
		/** The largest picture drawn, in pixels. */
		constexpr int64 MostPicturePixels = 4096LL * 4096;

		/** Whether the quad shows the whole of a sprite's cell. */
		bool IsWholePart(const FSpriteQuad& Quad)
		{
			return Quad.CellV1 > Quad.CellV0 && std::min(Quad.V0, Quad.V1) == Quad.CellV0 && std::max(Quad.V0, Quad.V1) == Quad.CellV1;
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
		Taken.bWhole = Taken.bWhole && IsWholePart(Quad) && (Quad.ColorCode & SemiTransparentPart) == 0;
	}

	void FSpriteFrameDrawer::Finish()
	{
		if (Sprites.empty()) return;
		const uint64 Started = Packs->DecodesStarted();
		std::vector<const FSpriteParts*> Waiting;
		for (const auto& [Number, Sprite] : Sprites)
		{
			if (Sprite.bWhole && Place(Sprite)) Waiting.push_back(&Sprite);
		}
		if (Packs->DecodesStarted() != Started)
		{
			Packs->WaitForDecodes();
			for (const FSpriteParts* Sprite : Waiting) Place(*Sprite);
		}
		// The cells of the parts no longer drawn, marked by Place.
		std::erase_if(Draw.SpriteCells, [](const FTextureRegion& Cell) { return Cell.Width == 0; });
	}

	bool FSpriteFrameDrawer::Place(const FSpriteParts& Sprite)
	{
		std::vector<const FSpriteQuad*> Quads;
		Quads.reserve(Sprite.Parts.size());
		for (const FPart& Part : Sprite.Parts) Quads.push_back(Part.Quad);
		const FSpriteFrameLookup Found = Packs->FindSpriteFrame(*Vram, Quads, MostPicturePixels);
		if (!Found.Image) return Found.bPending;
		const FPart& First = Sprite.Parts[0];
		const auto Corners = SpriteFrameCorners(*First.Quad, Found.Picture, Found.Unit);
		if (!Corners) return false;
		// The part's corners as drawn: its first triangle's three are its corners 0, 1 and 2.
		FFieldSceneCorner* const Drawn = &Draw.DynamicCorners[First.FirstCorner];
		const FFloat3 Origin = Drawn[0].Position;
		const FFloat3 Across = Drawn[1].Position - Origin;
		const FFloat3 Down = Drawn[2].Position - Origin;
		const int32 Width = Found.Picture.Right - Found.Picture.Left;
		const int32 Height = Found.Picture.Bottom - Found.Picture.Top;
		for (uint32 At = 0; At < QuadCorners; ++At)
		{
			const int32 Corner = QuadTriangleCorners[At];
			const std::array<float, 2>& Shares = (*Corners)[static_cast<std::size_t>(Corner)];
			const bool bLastColumn = ((Corner & 1) != 0) != Found.Picture.bTurned;
			Drawn[At].Position = Origin + Across * Shares[0] + Down * Shares[1];
			Drawn[At].TexCoord = FFloat2(bLastColumn ? static_cast<float>(Width) : 0.0f, (Corner & 2) != 0 ? static_cast<float>(Height) : 0.0f);
		}
		FFieldScenePolygonState& State = Draw.DynamicPolygons[First.Polygon];
		State.Texture = Found.View;
		State.TexelMin = 0;
		State.TexelMax = static_cast<uint32>(Width - 1) | static_cast<uint32>(Height - 1) << 8;
		const FTextureRegion Region{Found.View, 0, 0, static_cast<uint16>(Width), static_cast<uint16>(Height)};
		const bool bKnown = std::any_of(Draw.Pictures.begin(), Draw.Pictures.end(), [&Region](const FDrawnPicture& Picture) { return Picture.Region == Region; });
		if (!bKnown) Draw.Pictures.push_back({Region, Found.Image});
		for (const FPart& Part : Sprite.Parts)
		{
			if (Part.Cell != NoIndex) Draw.SpriteCells[static_cast<std::size_t>(Part.Cell)].Width = 0;
			if (&Part == &First) continue;
			for (uint32 At = 0; At < QuadCorners; ++At) Draw.DynamicCorners[Part.FirstCorner + At].Position = Origin;
			Draw.DynamicPolygons[Part.Polygon].Texture = NoTextureView;
		}
		return false;
	}
}
