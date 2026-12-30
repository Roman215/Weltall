#pragma once

#include "Graphics/SpriteFramePictures.h"
#include "Graphics/Texture.h"
#include "Graphics/Vram.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Weltall
{
	/** A part of a sprite's frame: its corners in the space of the frame's first part, where the original draws them, and the texels it shows. */
	struct FSpriteFramePart
	{
		FSpriteCorners Corners{};
		FTexturePage Page;
		FClutPosition Clut;
		int32 FirstU = 0;
		int32 FirstV = 0;
		int32 Width = 0;
		int32 Height = 0;
		/** Its texels' first column is at the corners 1 and 3, its first row at the corners 2 and 3. */
		bool bFromSecondColumn = false;
		bool bFromSecondRow = false;

		/** Its edges run along the frame's own axes. */
		bool IsLevel() const { return Corners[1][1] == Corners[0][1] && Corners[2][0] == Corners[0][0]; }
		/** Its edges: least across and down, most across and down. */
		std::array<float, 4> Edges() const;
	};

	/** The parts of a frame, in their order. None when the first one's matrix shows its plane edge on and another has a matrix of its own. */
	std::optional<std::vector<FSpriteFramePart>> SpriteFramePartsOf(std::span<const FSpriteQuad* const> Quads);

	/** A part's 15-bit colours row by row as they lie in VRAM, a hole 0; turned across or down where asked. */
	void ReadSpritePart(const FVram& Vram, const FSpriteFramePart& Part, bool bAcross, bool bDown, std::vector<uint16>& Texels, EVramUnits Whose = EVramUnits::Shown);

	/** An 8-bit channel as the packs' tools take it from a 5-bit one. */
	int32 PackChannel(uint32 Colour, uint32 Channel);

	/** The digest of Width x Height texels as RGBA after their size, turned across or down where asked. */
	uint64 HashSpriteTexels(std::span<const uint16> Texels, int32 Width, int32 Height, bool bAcross = false, bool bDown = false);
}
