#include "Graphics/SpriteFrameParts.h"

#include "Graphics/PackIndex.h"

#include <algorithm>
#include <cmath>

namespace Weltall
{
	std::array<float, 4> FSpriteFramePart::Edges() const
	{
		std::array<float, 4> Edges{Corners[0][0], Corners[0][1], Corners[0][0], Corners[0][1]};
		for (const std::array<float, 2>& Corner : Corners)
		{
			Edges = {std::min(Edges[0], Corner[0]), std::min(Edges[1], Corner[1]), std::max(Edges[2], Corner[0]), std::max(Edges[3], Corner[1])};
		}
		return Edges;
	}

	std::optional<std::vector<FSpriteFramePart>> SpriteFramePartsOf(std::span<const FSpriteQuad* const> Quads)
	{
		std::vector<FSpriteFramePart> Parts;
		Parts.reserve(Quads.size());
		for (const FSpriteQuad* Quad : Quads)
		{
			const std::optional<FSpriteCorners> Corners = SpritePartCorners(Quads.front()->Matrix, *Quad, Quad->OriginalAcross);
			if (!Corners)
			{
				return std::nullopt;
			}
			FSpriteFramePart& Part = Parts.emplace_back();
			Part.Corners = *Corners;
			Part.Page = FTexturePage::FromPortAttribute(Quad->TexturePage);
			Part.Clut = FClutPosition::FromPortAttribute(Quad->Clut);
			Part.FirstU = std::min<int32>(Quad->U0, Quad->U1);
			Part.FirstV = std::min<int32>(Quad->V0, Quad->V1);
			Part.Width = std::max(1, std::abs(Quad->U1 - Quad->U0));
			Part.Height = std::max(1, std::abs(Quad->V1 - Quad->V0));
			Part.bFromSecondColumn = Quad->U1 < Quad->U0;
			Part.bFromSecondRow = Quad->V1 < Quad->V0;
		}
		return Parts;
	}

	void ReadSpritePart(const FVram& Vram, const FSpriteFramePart& Part, bool bAcross, bool bDown, std::vector<uint16>& Texels, EVramUnits Whose)
	{
		Texels.resize(static_cast<std::size_t>(Part.Width) * static_cast<std::size_t>(Part.Height));
		for (int32 Row = 0; Row < Part.Height; ++Row)
		{
			for (int32 Column = 0; Column < Part.Width; ++Column)
			{
				const int32 X = bAcross ? Part.Width - 1 - Column : Column;
				const int32 Y = bDown ? Part.Height - 1 - Row : Row;
				Texels[static_cast<std::size_t>(Y) * static_cast<std::size_t>(Part.Width) + static_cast<std::size_t>(X)] =
					FetchTexel(Vram, Part.Page, Part.Clut, static_cast<uint8>(Part.FirstU + Column), static_cast<uint8>(Part.FirstV + Row), Whose);
			}
		}
	}

	int32 PackChannel(uint32 Colour, uint32 Channel)
	{
		return static_cast<int32>(Colour >> (5 * Channel) & 31) * 255 / 31;
	}

	uint64 HashSpriteTexels(std::span<const uint16> Texels, int32 Width, int32 Height, bool bAcross, bool bDown)
	{
		uint64 Hash = PackHashNumber(static_cast<uint32>(Height), 4, PackHashNumber(static_cast<uint32>(Width), 4, PackHashStart));
		for (int32 Row = 0; Row < Height; ++Row)
		{
			for (int32 Column = 0; Column < Width; ++Column)
			{
				const int32 X = bAcross ? Width - 1 - Column : Column;
				const int32 Y = bDown ? Height - 1 - Row : Row;
				const uint32 Colour = Texels[static_cast<std::size_t>(Y * Width + X)];
				std::array<uint8, 4> Pixel{};
				if (Colour != 0)
				{
					Pixel = {static_cast<uint8>(PackChannel(Colour, 0)), static_cast<uint8>(PackChannel(Colour, 1)), static_cast<uint8>(PackChannel(Colour, 2)), 255};
				}
				Hash = PackHashBytes(Pixel, Hash);
			}
		}
		return Hash;
	}
}
