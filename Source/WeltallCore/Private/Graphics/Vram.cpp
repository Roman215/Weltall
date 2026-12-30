#include "Graphics/Vram.h"

#include "Foundation/Crc32.h"

#include <algorithm>
#include <atomic>

namespace Weltall
{
	namespace
	{
		std::atomic<uint32> LineagesMade{0};

		/** Whether two spans of a wrapping axis share a unit. */
		bool SpansMeet(int32 StartA, int32 LengthA, int32 StartB, int32 LengthB, int32 Limit)
		{
			LengthA = std::min(LengthA, Limit);
			LengthB = std::min(LengthB, Limit);
			if (LengthA <= 0 || LengthB <= 0)
			{
				return false;
			}
			const int32 Offset = ((StartB - StartA) % Limit + Limit) % Limit;
			return Offset < LengthA || Offset + LengthB > Limit;
		}

		bool IsInPortRows(int32 Y) { return Y >= FVram::Height; }

		/** Where in a recoloured image's units the unit lies; none where it lies beside it. */
		std::optional<std::size_t> PlaceIn(const FVramRect& Rect, int32 X, int32 Y)
		{
			const int32 Column = (X - Rect.X) & (FVram::Width - 1);
			const int32 Row = IsInPortRows(Rect.Y) ? Y - Rect.Y : (Y - Rect.Y) & (FVram::Height - 1);
			if (IsInPortRows(Rect.Y) != IsInPortRows(Y) || Column >= Rect.Width || Row < 0 || Row >= Rect.Height)
			{
				return std::nullopt;
			}
			return static_cast<std::size_t>(Row * Rect.Width + Column);
		}
	}

	FVram::FVram()
		: Units(static_cast<std::size_t>(Width) * Rows, 0), Edges(static_cast<std::size_t>(Width) * Rows, 0),
		  LineageNumber(++LineagesMade), TileRevisions(static_cast<std::size_t>(TilesAcross) * TilesDown, 0)
	{
	}

	void FVram::Upload(const FVramImage& Image)
	{
		WriteUnits(Image, Image.Glyphs);
		Tracker.Upload(Image.Rect, Image.Own ? Image.Own->Units : Image.Units, Image.Kind != EVramUploadKind::Other ? Image.Kind : UploadKind);
	}

	void FVram::UploadCopy(const FVramImage& Image, const FVramRect& From)
	{
		// The text under From comes with its units.
		FVramGlyphs Copied;
		if (!Glyphs.Marks.empty())
		{
			Copied.Font = Glyphs.Font;
			Copied.Marks.reserve(Image.Units.size());
			for (int32 Row = 0; Row < Image.Rect.Height; ++Row)
			{
				for (int32 Column = 0; Column < Image.Rect.Width; ++Column)
				{
					Copied.Marks.push_back(Glyphs.Marks[static_cast<std::size_t>(((From.Y + Row) & (Height - 1)) * Width + ((From.X + Column) & (Width - 1)))]);
				}
			}
		}
		WriteUnits(Image, Copied);
		Tracker.Copy(From, Image.Rect.X, Image.Rect.Y);
	}

	void FVram::UploadFill(const FVramImage& Image)
	{
		WriteUnits(Image, {});
		Tracker.Fill(Image.Rect);
	}

	void FVram::WriteUnits(const FVramImage& Image, const FVramGlyphs& Typed)
	{
		++Uploads;
		if (bTrackingWrites)
		{
			Writes.push_back(Image.Rect);
		}
		std::erase_if(PictureList, [&Image](const FVramPicture& Picture)
		{
			return SpansMeet(Picture.Rect.X, Picture.Rect.Width, Image.Rect.X, Image.Rect.Width, Width) &&
				SpansMeet(Picture.Rect.Y, Picture.Rect.Height, Image.Rect.Y, Image.Rect.Height, Height);
		});
		if (Image.Picture)
		{
			PictureList.push_back({Image.Rect, *Image.Picture});
		}
		FollowRecoloured(Image);
		const int32 RectWidth = Image.Rect.Width;
		const int32 RectHeight = Image.Rect.Height;
		for (int32 Row = 0; Row < RectHeight; ++Row)
		{
			const int32 Y = (Image.Rect.Y + Row) & (Height - 1);
			uint8 RowEdges = 0;
			if (Image.bSeparateTexture)
			{
				RowEdges = static_cast<uint8>((Row == 0 ? VramEdge::Top : 0) | (Row == RectHeight - 1 ? VramEdge::Bottom : 0));
			}
			for (int32 Column = 0; Column < RectWidth; ++Column)
			{
				const int32 X = (Image.Rect.X + Column) & (Width - 1);
				const std::size_t At = static_cast<std::size_t>(Y * Width + X);
				Units[At] = Image.Units[static_cast<std::size_t>(Row * RectWidth + Column)];
				uint8 UnitEdges = RowEdges;
				if (Image.bSeparateTexture)
				{
					UnitEdges = static_cast<uint8>(UnitEdges | (Column == 0 ? VramEdge::Left : 0) | (Column == RectWidth - 1 ? VramEdge::Right : 0));
				}
				Edges[At] = UnitEdges;
			}
		}
		const bool bTyped = Typed.Font != nullptr && Typed.Marks.size() == Image.Units.size();
		if (bTyped)
		{
			Glyphs.Font = Typed.Font;
			Glyphs.Marks.resize(static_cast<std::size_t>(Width) * Height, 0);
		}
		if (!Glyphs.Marks.empty())
		{
			for (int32 Row = 0; Row < RectHeight; ++Row)
			{
				const int32 Y = (Image.Rect.Y + Row) & (Height - 1);
				for (int32 Column = 0; Column < RectWidth; ++Column)
				{
					Glyphs.Marks[static_cast<std::size_t>(Y * Width + ((Image.Rect.X + Column) & (Width - 1)))]
						= bTyped ? Typed.Marks[static_cast<std::size_t>(Row * RectWidth + Column)] : 0;
				}
			}
		}
		// Each tile the rectangle touches once, stepping from tile edge to tile edge as the wrapped coordinates cross them.
		for (int32 Row = 0; Row < std::min(RectHeight, Height);)
		{
			const int32 Y = (Image.Rect.Y + Row) & (Height - 1);
			for (int32 Column = 0; Column < std::min(RectWidth, Width);)
			{
				const int32 X = (Image.Rect.X + Column) & (Width - 1);
				TileRevisions[static_cast<std::size_t>(Y / TileHeight * TilesAcross + X / TileWidth)] = Uploads;
				Column += TileWidth - X % TileWidth;
			}
			Row += TileHeight - Y % TileHeight;
		}
	}

	void FVram::FollowRecoloured(const FVramImage& Image)
	{
		std::erase_if(Recoloured, [&Image](const FVramRecoloured& Earlier)
		{
			return IsInPortRows(Earlier.Rect.Y) == IsInPortRows(Image.Rect.Y) && SpansMeet(Earlier.Rect.X, Earlier.Rect.Width, Image.Rect.X, Image.Rect.Width, Width) &&
				SpansMeet(Earlier.Rect.Y, Earlier.Rect.Height, Image.Rect.Y, Image.Rect.Height, Height);
		});
		if (Image.Own)
		{
			Recoloured.push_back({Image.Rect, Image.Own});
		}
	}

	const FVramRecoloured* FVram::RecolouredAt(int32 X, int32 Y) const
	{
		const auto Found = std::ranges::find_if(Recoloured, [X, Y](const FVramRecoloured& Each) { return PlaceIn(Each.Rect, X, Y).has_value(); });
		return Found != Recoloured.end() ? &*Found : nullptr;
	}

	uint16 FVram::OwnTexelAt(int32 X, int32 Y) const
	{
		const FVramRecoloured* const Found = RecolouredAt(X, Y);
		return Found != nullptr ? Found->Own->Units[*PlaceIn(Found->Rect, X, Y)] : TexelAt(X, Y);
	}

	void FVram::UploadToPortRows(const FVramImage& Image)
	{
		++Uploads;
		FollowRecoloured(Image);
		const int32 RectWidth = Image.Rect.Width;
		const int32 RectHeight = Image.Rect.Height;
		for (int32 Row = 0; Row < RectHeight; ++Row)
		{
			const int32 Y = Image.Rect.Y + Row;
			if (Y < Height || Y >= Rows)
			{
				continue;
			}
			for (int32 Column = 0; Column < RectWidth; ++Column)
			{
				const std::size_t At = static_cast<std::size_t>(Y * Width + ((Image.Rect.X + Column) & (Width - 1)));
				Units[At] = Image.Units[static_cast<std::size_t>(Row * RectWidth + Column)];
				Edges[At] = Image.bSeparateTexture
					? static_cast<uint8>((Row == 0 ? VramEdge::Top : 0) | (Row == RectHeight - 1 ? VramEdge::Bottom : 0) | (Column == 0 ? VramEdge::Left : 0)
						| (Column == RectWidth - 1 ? VramEdge::Right : 0))
					: 0;
			}
		}
	}

	void FVram::NoteReadback(const FVramRect& Rect)
	{
		std::vector<uint16> Read;
		Read.reserve(static_cast<std::size_t>(std::max(0, Rect.Width * Rect.Height)));
		for (int32 Row = 0; Row < Rect.Height; ++Row)
		{
			for (int32 Column = 0; Column < Rect.Width; ++Column)
			{
				Read.push_back(At(Rect.X + Column, Rect.Y + Row));
			}
		}
		Tracker.Readback(Rect, Crc32OfUnits(Read));
	}

	FVramTiles FVram::TilesChangedSince(uint32 Earlier) const
	{
		FVramTiles Tiles{};
		for (int32 TileY = 0; TileY < TilesDown; ++TileY)
		{
			for (int32 TileX = 0; TileX < TilesAcross; ++TileX)
			{
				if (TileRevisions[static_cast<std::size_t>(TileY * TilesAcross + TileX)] > Earlier)
				{
					Tiles[static_cast<std::size_t>(TileY)] |= uint64{1} << TileX;
				}
			}
		}
		return Tiles;
	}

	uint32 FVram::RevisionOver(const FVramRect& Rect) const
	{
		if (Rect.Width <= 0 || Rect.Height <= 0) return 0;
		if (Rect.Y >= Height) return Uploads;
		uint32 Latest = 0;
		for (int32 Row = 0; Row < std::min<int32>(Rect.Height, Height);)
		{
			const int32 Y = (Rect.Y + Row) & (Height - 1);
			for (int32 Column = 0; Column < std::min<int32>(Rect.Width, Width);)
			{
				const int32 X = (Rect.X + Column) & (Width - 1);
				Latest = std::max(Latest, TileRevisions[static_cast<std::size_t>(Y / TileHeight * TilesAcross + X / TileWidth)]);
				Column += TileWidth - X % TileWidth;
			}
			Row += TileHeight - Y % TileHeight;
		}
		return Latest;
	}
}
