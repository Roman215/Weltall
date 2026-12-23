#include "Game/ScreenLineDrawing.h"

#include "Text/MesCharacters.h"
#include "Text/MesFont.h"
#include "Text/MesRender.h"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace Weltall
{
	namespace
	{
		/**
		 * The line's picture in 4-bit pages at VRAM's corner, as wide as the screen, its pixels a glyph's values (1 the
		 * letter, 2 its outline, 3 a letter's pixel beside another), and the two palettes it is read with: the letters with
		 * their outlines, and the letters alone. A sprite reads no more than a page's width across, so a line wider than a
		 * page is drawn as two sprites, the second from the page beside the first.
		 */
		constexpr int32 PictureWidth = 320;
		constexpr int32 UnitPixels = 4;
		constexpr int32 PictureUnits = PictureWidth / UnitPixels;
		constexpr int32 PageWidth = 256;
		constexpr FClutPosition Shade{0, 16};
		constexpr FClutPosition Letters{16, 16};

		/** Sixteen colours at a palette's place. */
		FVramImage PaletteAt(const FClutPosition& Place, std::vector<uint16> Colors)
		{
			Colors.resize(16, 0);
			return {{static_cast<int16>(Place.X), static_cast<int16>(Place.Y), 16, 1}, std::move(Colors)};
		}

		/** White, with the bit that lets a texel blend. */
		constexpr uint16 Ink = 0xFFFF;

		FDrawColor Grey(int32 Level)
		{
			const uint8 Value = static_cast<uint8>(std::clamp(Level, 0, 255));
			return {Value, Value, Value};
		}

		/** The picture's Width columns through Palette as sprites at X and Y, a page's width each. */
		void AddTextSprites(FDrawList& Out, int32 X, int32 Y, int32 Width, FClutPosition Palette, EBlendMode Blend, int32 Level, const FScreenRect& Clip)
		{
			for (int32 Left = 0; Left < Width; Left += PageWidth)
			{
				FDrawTexture Texture;
				Texture.Page.X = Left / UnitPixels;
				Texture.Page.Depth = ETextureDepth::Indexed4;
				Texture.Page.Blend = Blend;
				Texture.Clut = Palette;
				FDrawPrimitive Sprite = MakeSprite(X + Left, Y, std::min(PageWidth, Width - Left), FMesFont::CellHeight, Texture, 0, 0, Grey(Level));
				Sprite.Blend = EDrawBlend::SemiTransparent;
				Sprite.Clip = Clip;
				Out.Primitives.push_back(Sprite);
			}
		}
	}

	int32 FScreenLineDrawing::Prepare(std::string_view Line, const FMesFont& Font)
	{
		if (Drawn == Line && !Drawn.empty())
		{
			return TextWidth;
		}
		Drawn = std::string(Line);
		FVramImage Picture{{0, 0, PictureUnits, FMesFont::CellHeight}, std::vector<uint16>(PictureUnits * FMesFont::CellHeight, 0)};
		const FMesImage Typed = MesImageOf(&Font, Picture);
		int32 Left = 0;
		for (std::string_view Rest = Drawn; !Rest.empty();)
		{
			const auto [Code, Bytes] = PlainCodeAt(Font, Rest);
			Rest.remove_prefix(Bytes);
			const int32 Advance = Font.WidthUnits(Code) * Font.UnitPixels();
			if (Left + FMesFont::CellWidth > PictureWidth)
			{
				break;
			}
			const FMesFont::FCell Cell = Font.Cell(Code);
			for (int32 Row = 0; Row < FMesFont::CellHeight; ++Row)
			{
				for (int32 Column = 0; Column < FMesFont::CellWidth; ++Column)
				{
					const uint32 Value = Cell[static_cast<std::size_t>(Row * FMesFont::CellWidth + Column)];
					const int32 X = Left + Column;
					uint16& Unit = Picture.Units[static_cast<std::size_t>(Row * PictureUnits + X / UnitPixels)];
					Unit = static_cast<uint16>(Unit | Value << (X % UnitPixels * 4));
				}
			}
			MarkMesGlyph(Font, Code, Typed, Left / UnitPixels, 0);
			Left += Advance;
		}
		PictureVram.Upload(Picture);
		PictureVram.Upload(PaletteAt(Shade, {0, Ink, Ink, Ink}));
		PictureVram.Upload(PaletteAt(Letters, {0, Ink, 0, Ink}));
		// The last glyph's cell may reach past its advance.
		TextWidth = std::min(Left + FMesFont::CellWidth, PictureWidth);
		return TextWidth;
	}

	void FScreenLineDrawing::Add(int32 X, int32 Y, int32 Strength, const FScreenRect& Clip, FDrawList& Out) const
	{
		// A texel is doubled at 255: the outlines take everything away, the letters come out white.
		AddTextSprites(Out, X, Y, TextWidth, Shade, EBlendMode::Subtract, Strength, Clip);
		AddTextSprites(Out, X, Y, TextWidth, Letters, EBlendMode::Add, Strength, Clip);
	}
}
