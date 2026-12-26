#pragma once

#include "Scene/FieldDrawBuilder.h"

#include <map>
#include <optional>
#include <span>
#include <vector>

namespace Weltall
{
	/** A sprite drawn in pieces on one side of a line through it: its parts before the line cut them, and the line in their units. */
	struct FSpriteCut
	{
		std::span<const FSpriteQuad> Uncut;
		float Line = 0.0f;
		bool bAbove = false;
	};

	/**
	 * Draws the pictures a texture pack holds of sprites' whole frames (IScenePictures::FindSpriteFrame) in place of the
	 * parts a scene's drawing has for them: the first drawn of a sprite's parts takes the whole picture, where the parts lie
	 * as drawn, with its own order, colour and depth, and the others draw nothing; or where they lie apart, each takes its
	 * piece of the picture. A sprite only some of whose parts blend keeps them, and so does one whose picture is still being
	 * read.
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
		/** Tells what the parts added to the sprite are the pieces of; the uncut parts must last until Finish. */
		void SetCut(uint32 Sprite, const FSpriteCut& Cut);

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
			std::optional<FSpriteCut> Cut;
			/** All its parts are drawn uncut. */
			bool bWhole = true;
			/** All its parts are opaque, or all blend the same way. */
			bool bAlike = true;

			bool HasFrame() const { return bAlike && !Parts.empty() && (bWhole || Cut); }
		};

		/** Draws the sprite's picture; true when it is still being read. */
		bool Place(const FSpriteParts& Sprite);
		/** Draws all of the picture, or what of it lies on the cut's side, by the sprite's first part; Space is the matrix its corners lie under. */
		void PlaceWhole(const FSpriteParts& Sprite, const FSpriteFrameLookup& Found, const FGteMatrix& Space);
		/** Draws each part's piece of the picture. */
		void PlaceCuts(std::span<const FPart* const> Parts, const FSpriteFrameLookup& Found);
		/** Takes the picture into the drawing. */
		void Show(const FSpriteFrameLookup& Found);
		/** The part draws nothing. */
		void Hide(const FPart& Part);

		FFieldSceneDraw& Draw;
		/** Null where there is nothing to draw. */
		IScenePictures* Packs;
		const FVram* Vram;
		std::map<uint32, FSpriteParts> Sprites;
	};
}
