#pragma once

#include "Scene/FieldDrawBuilder.h"

#include <map>
#include <vector>

namespace Weltall
{
	/**
	 * Draws the pictures a texture pack holds of sprites' whole frames (IScenePictures::FindSpriteFrame) in place of the
	 * parts a scene's drawing has for them: the first drawn of a sprite's parts takes the whole picture, where the parts lie
	 * as drawn, with its own order, colour and depth, and the others draw nothing. A sprite some of whose parts blend or are
	 * cut at a line keeps them, and so does one whose picture is still being read.
	 */
	class FSpriteFrameDrawer
	{
	public:
		/** Of the sprites drawn from SpriteVram into InDraw. It does nothing without packs and VRAM, or where no pack holds whole frames. */
		FSpriteFrameDrawer(FFieldSceneDraw& InDraw, IScenePictures* InPacks, const FVram* SpriteVram);

		/**
		 * Takes the quad added to the drawing last as a part of the sprite numbered Sprite, the parts in the order they are
		 * drawn; Quad must last until Finish. Cell is its place in the drawing's SpriteCells, if it has one.
		 */
		void AddPart(uint32 Sprite, const FSpriteQuad& Quad, int32 Cell = NoIndex);

		/** Draws the pictures, waiting a little for those only now being read. */
		void Finish();

	private:
		struct FPart
		{
			const FSpriteQuad* Quad = nullptr;
			std::size_t FirstCorner = 0;
			std::size_t Polygon = 0;
			int32 Cell = NoIndex;
		};

		struct FSpriteParts
		{
			std::vector<FPart> Parts;
			bool bWhole = true;
		};

		/** Draws the sprite's picture; true when it is still being read. */
		bool Place(const FSpriteParts& Sprite);

		FFieldSceneDraw& Draw;
		/** Null where there is nothing to draw. */
		IScenePictures* Packs;
		const FVram* Vram;
		std::map<uint32, FSpriteParts> Sprites;
	};
}
