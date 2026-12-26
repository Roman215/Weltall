#include "Graphics/TexelKinds.h"

#include "Graphics/TextureRegion.h"

#include <algorithm>
#include <bit>

namespace Weltall
{
	namespace
	{
		constexpr int32 LastTexel = 255;
		constexpr std::size_t FirstPlaces = 1024;
		constexpr std::size_t MostPlaces = 65536;
		/** The answers at hand: a small part of a processor's cache holds them all. */
		constexpr std::size_t AnswerPlaces = 8192;
		/** More than any scene has of its own. */
		constexpr uint32 MostPolygons = 65536;
		/** What a question is packed into: a view's 24 bits over its rectangle, and above them a bit always set, the margin, and the rest of it. */
		constexpr uint32 ViewBits = 0xFFFFFF;
		constexpr uint64 AskedBit = uint64{1} << 56;
		constexpr uint64 FilteredBit = uint64{1} << 62;
		constexpr uint64 ClutOnlyBit = uint64{1} << 63;
		constexpr std::array<uint8, 3> KindBits{TexelKinds::Plain, TexelKinds::SemiTransparent, TexelKinds::Transparent};

		uint64 PackQuestion(uint32 View, const FTexelRect& Rect, int32 Margin, bool bClutOnly, bool bFiltered)
		{
			return static_cast<uint64>(View) << 32 | static_cast<uint64>(Rect.FirstU) << 24 | static_cast<uint64>(Rect.FirstV) << 16
				| static_cast<uint64>(Rect.LastU) << 8 | Rect.LastV | static_cast<uint64>(Margin & 0x1F) << 57 | AskedBit | (bClutOnly ? ClutOnlyBit : 0)
				| (bFiltered ? FilteredBit : 0);
		}

		/** Where a packed question's place is among a power of two of them. */
		std::size_t HashedPlace(uint64 Asked, std::size_t Places)
		{
			const uint64 Hash = Asked * 0x9E3779B97F4A7C15ULL;
			return static_cast<std::size_t>(Hash ^ Hash >> 32) & (Places - 1);
		}

		/** What a packed question asks about. */
		struct FQuestion
		{
			uint32 View;
			FTexelRect Rect;
			int32 Margin;
			bool bClutOnly;

			explicit FQuestion(uint64 Asked)
				: View(static_cast<uint32>(Asked >> 32) & ViewBits),
				  Rect{static_cast<uint8>(Asked >> 24), static_cast<uint8>(Asked >> 16), static_cast<uint8>(Asked >> 8), static_cast<uint8>(Asked)},
				  Margin(static_cast<int32>(Asked >> 57 & 0x1F)), bClutOnly((Asked & ClutOnlyBit) != 0)
			{
			}
		};

		/** The bits from First on, Count of them, coming round at the end. */
		uint64 BitsFrom(int32 First, int32 Count)
		{
			return std::rotl(Count < 64 ? (uint64{1} << Count) - 1 : ~uint64{0}, First);
		}

		/** The texels of a rectangle and a margin about it, each way. */
		struct FReach
		{
			int32 FirstU;
			int32 FirstV;
			int32 LastU;
			int32 LastV;

			FReach(const FTexelRect& Rect, int32 Margin)
				: FirstU(Rect.FirstU - Margin), FirstV(Rect.FirstV - Margin), LastU(Rect.LastU + Margin), LastV(Rect.LastV + Margin)
			{
			}

			bool IsWithinPage() const { return FirstU >= 0 && FirstV >= 0 && LastU <= LastTexel && LastV <= LastTexel && FirstU <= LastU && FirstV <= LastV; }
		};

		/** What of its page a reach reads. */
		FTextureRegion RegionRead(uint32 View, const FReach& Reach)
		{
			const auto Kept = [](int32 Texel) { return static_cast<uint8>(std::clamp(Texel, 0, LastTexel)); };
			return TextureRegionBetween(View, Kept(Reach.FirstU), Kept(Reach.FirstV), Kept(Reach.LastU), Kept(Reach.LastV));
		}

		int32 ClutColors(ETextureDepth Depth)
		{
			return Depth == ETextureDepth::Indexed4 ? 16 : 256;
		}

		void Set(FTexelIndices& Indices, uint32 Index)
		{
			Indices[Index / 64] |= uint64{1} << (Index % 64);
		}

		/** The index of the texel at (U, V) of an indexed page, as FetchTexel reads it. */
		uint32 IndexAt(const FVram& Vram, const FTexturePage& Page, int32 U, int32 V)
		{
			if (Page.Depth == ETextureDepth::Indexed4)
			{
				return Vram.TexelAt(Page.X + U / 4, Page.Y + V) >> (U % 4 * 4) & 0x0F;
			}
			return Vram.TexelAt(Page.X + U / 2, Page.Y + V) >> (U % 2 * 8) & 0xFF;
		}

		/** The indices an indexed page's texels hold: every one its CLUT has a colour for where the texels cannot tell. */
		FTexelIndices UsedIndices(const FVram& Vram, const FTexturePage& Page, const FReach& Reach, bool bClutOnly)
		{
			FTexelIndices Used{};
			if (bClutOnly || !Reach.IsWithinPage())
			{
				for (int32 Index = 0; Index < ClutColors(Page.Depth); ++Index)
				{
					Set(Used, static_cast<uint32>(Index));
				}
				return Used;
			}
			for (int32 V = Reach.FirstV; V <= Reach.LastV; ++V)
			{
				for (int32 U = Reach.FirstU; U <= Reach.LastU; ++U)
				{
					Set(Used, IndexAt(Vram, Page, U, V));
				}
			}
			return Used;
		}

		uint8 DirectKinds(const FVram& Vram, const FTexturePage& Page, const FReach& Reach, bool bClutOnly)
		{
			if (bClutOnly || !Reach.IsWithinPage())
			{
				return TexelKinds::Any;
			}
			uint8 Kinds = 0;
			for (int32 V = Reach.FirstV; V <= Reach.LastV && Kinds != TexelKinds::Any; ++V)
			{
				for (int32 U = Reach.FirstU; U <= Reach.LastU; ++U)
				{
					Kinds |= TexelKindOf(Vram.TexelAt(Page.X + U, Page.Y + V));
				}
			}
			return Kinds;
		}

		std::array<FTexelIndices, 3> ClutKinds(const FVram& Vram, const FClutPosition& Clut, ETextureDepth Depth)
		{
			std::array<FTexelIndices, 3> Kinds{};
			for (int32 Index = 0; Index < ClutColors(Depth); ++Index)
			{
				const uint8 Kind = TexelKindOf(Vram.TexelAt(Clut.X + Index, Clut.Y));
				Set(Kinds[static_cast<std::size_t>(std::ranges::find(KindBits, Kind) - KindBits.begin())], static_cast<uint32>(Index));
			}
			return Kinds;
		}

		/** The kinds of the colours the used indices have. */
		uint8 KindsOf(const FTexelIndices& Used, const std::array<FTexelIndices, 3>& Clut)
		{
			uint8 Kinds = 0;
			for (std::size_t Kind = 0; Kind < Clut.size(); ++Kind)
			{
				uint64 Found = 0;
				for (std::size_t Word = 0; Word < Used.size(); ++Word)
				{
					Found |= Used[Word] & Clut[Kind][Word];
				}
				Kinds |= Found != 0 ? KindBits[Kind] : uint8{0};
			}
			return Kinds;
		}
	}

	uint8 TexelKindsWithin(const FVram& Vram, const FTexturePage& Page, const FClutPosition& Clut, const FTexelRect& Rect, int32 Margin, bool bClutOnly)
	{
		const FReach Reach(Rect, Margin);
		return Page.Depth == ETextureDepth::Direct15 ? DirectKinds(Vram, Page, Reach, bClutOnly)
			: KindsOf(UsedIndices(Vram, Page, Reach, bClutOnly), ClutKinds(Vram, Clut, Page.Depth));
	}

	void FTexelKindCache::Follow(const FVram& InVram, const IReplacedTexels* InReplaced)
	{
		const uint64 Set = InReplaced != nullptr ? InReplaced->Set() : 0;
		const bool bForget = Vram == nullptr || InVram.Lineage() != Lineage || Table.size() > MostPlaces;
		const bool bSame = !bForget && InVram.Revision() == Revision && Set == ReplacedSet;
		const bool bUploads = !bForget && InVram.Revision() > Revision && Set == ReplacedSet;
		Vram = &InVram;
		Replaced = InReplaced;
		if (bSame)
		{
			return;
		}
		if (bForget)
		{
			Table.clear();
			Taken = 0;
			KnownTexels.clear();
			KnownCluts.clear();
			Lineage = InVram.Lineage();
		}
		if (bUploads)
		{
			Changed = InVram.TilesChangedSince(Revision);
			ChangedRows = 0;
			for (std::size_t Row = 0; Row < Changed.size(); ++Row)
			{
				ChangedRows |= Changed[Row] != 0 ? uint64{1} << Row : 0;
			}
			++Round;
		}
		else
		{
			StartOver();
		}
		Revision = InVram.Revision();
		ReplacedSet = Set;
	}

	void FTexelKindCache::StartOver()
	{
		FirstRound = ++Round;
	}

	FTexelKindCache::FTilesUnder FTexelKindCache::TilesUnder(uint64 Asked)
	{
		static_assert(FVram::TilesAcross == 64 && FVram::TilesDown == 64, "a bit for each column and each row");
		const FQuestion Question(Asked);
		const FTexturePage Page = TextureViewPage(Question.View);
		const FClutPosition Clut = TextureViewClut(Question.View);
		const bool bIndexed = Page.Depth != ETextureDepth::Direct15;
		if (Page.Y >= FVram::Height || (bIndexed && Clut.Y >= FVram::Height))
		{
			return {.bPortRows = true};
		}
		const auto SpanOf = [](const FVramRect& Rect) -> FTileSpan
		{
			const int32 Column = Rect.X / FVram::TileWidth;
			const int32 Row = Rect.Y / FVram::TileHeight;
			return {BitsFrom(Column, (Rect.X + Rect.Width - 1) / FVram::TileWidth - Column + 1), BitsFrom(Row, (Rect.Y + Rect.Height - 1) / FVram::TileHeight - Row + 1)};
		};
		FTilesUnder Under;
		if (bIndexed)
		{
			Under.Clut = SpanOf({static_cast<int16>(Clut.X), static_cast<int16>(Clut.Y), static_cast<int16>(ClutColors(Page.Depth)), 1});
		}
		if (!Question.bClutOnly)
		{
			Under.Texels = SpanOf(TextureRegionUnits(RegionRead(Question.View, FReach(Question.Rect, Question.Margin))));
		}
		return Under;
	}

	FTexelKindCache::FKnown& FTexelKindCache::PlaceOf(uint64 Asked)
	{
		if ((Taken + 1) * 2 > Table.size())
		{
			std::vector<FKnown> Before(std::max(Table.size() * 2, FirstPlaces));
			Before.swap(Table);
			for (const FKnown& Known : Before)
			{
				if (Known.Asked != 0)
				{
					PlaceOf(Known.Asked) = Known;
				}
			}
		}
		std::size_t Place = HashedPlace(Asked, Table.size());
		while (Table[Place].Asked != 0 && Table[Place].Asked != Asked)
		{
			Place = (Place + 1) & (Table.size() - 1);
		}
		return Table[Place];
	}

	void FTexelKindCache::Refresh(FTexels& Texels, uint32 View, const FTexelRect& Rect, int32 Margin) const
	{
		if (Texels.Seen == Revision)
		{
			return;
		}
		Texels.Seen = Revision;
		const FReach Reach(Rect, Margin);
		const uint32 Now = TextureRegionRevision(*Vram, RegionRead(View, Reach));
		if (Texels.Revision == Now)
		{
			return;
		}
		Texels.Revision = Now;
		const FTexturePage Page = TextureViewPage(View);
		if (Page.Depth == ETextureDepth::Direct15)
		{
			Texels.Kinds = DirectKinds(*Vram, Page, Reach, false);
		}
		else
		{
			Texels.Used = UsedIndices(*Vram, Page, Reach, false);
		}
	}

	void FTexelKindCache::Refresh(FClut& Clut, uint32 View) const
	{
		if (Clut.Seen == Revision)
		{
			return;
		}
		Clut.Seen = Revision;
		if (const uint32 Now = TextureViewClutRevision(*Vram, View); Clut.Revision != Now)
		{
			Clut.Revision = Now;
			Clut.Kinds = ClutKinds(*Vram, TextureViewClut(View), TextureViewPage(View).Depth);
		}
	}

	uint8 FTexelKindCache::KindsDrawn(const FKnown& Known) const
	{
		if (ReplacedSet == 0)
		{
			return Known.Original;
		}
		const FQuestion Question(Known.Asked);
		const FTexelRect Rect = Question.bClutOnly ? FTexelRect{0, 0, LastTexel, LastTexel} : Question.Rect;
		return Replaced->KindsWithin(Question.View, Rect, (Known.Asked & FilteredBit) != 0, Known.Original);
	}

	bool FTexelKindCache::IsOutdated()
	{
		if (Replaced == nullptr || Replaced->Set() == ReplacedSet)
		{
			return false;
		}
		ReplacedSet = Replaced->Set();
		const bool bOutdated = std::ranges::any_of(Table,
			[this](const FKnown& Known) { return Known.Asked != 0 && Known.Round >= FirstRound && KindsDrawn(Known) != Known.Kinds; });
		if (bOutdated)
		{
			StartOver();
		}
		return bOutdated;
	}

	void FTexelKindCache::FAnswers::Resize(std::size_t Places)
	{
		Given.resize(Places);
		Under.resize(Places);
	}

	bool FTexelKindCache::IsChanged(const FTilesUnder& Under) const
	{
		const auto IsWritten = [this](const FTileSpan& Span)
		{
			for (uint64 Rows = Span.Rows & ChangedRows; Rows != 0; Rows &= Rows - 1)
			{
				if ((Changed[static_cast<std::size_t>(std::countr_zero(Rows))] & Span.Columns) != 0)
				{
					return true;
				}
			}
			return false;
		};
		return Under.bPortRows || IsWritten(Under.Clut) || IsWritten(Under.Texels);
	}

	uint8 FTexelKindCache::Kinds(uint32 View, const FTexelRect& Rect, int32 Margin, bool bClutOnly, bool bFiltered, uint32 Polygon)
	{
		const bool bPolygon = Polygon < MostPolygons;
		FAnswers& AtHand = bPolygon ? OfPolygons : Answers;
		if (bPolygon ? Polygon >= AtHand.Given.size() : AtHand.Given.empty())
		{
			AtHand.Resize(bPolygon ? std::bit_ceil(Polygon + 1) : AnswerPlaces);
		}
		const uint64 Asked = PackQuestion(View, Rect, Margin, bClutOnly, bFiltered);
		std::size_t Place = Polygon;
		if (!bPolygon)
		{
			Place = HashedPlace(Asked, AtHand.Given.size());
			const FAnswer& Beside = AtHand.Given[Place ^ 1];
			if (AtHand.Given[Place].Asked != Asked && (Beside.Asked == Asked || Beside.Round < AtHand.Given[Place].Round))
			{
				Place ^= 1;
			}
		}
		FAnswer& Answer = AtHand.Given[Place];
		if (Answer.Asked != Asked)
		{
			Answer = {Asked, Round, Find(Asked)};
			AtHand.Under[Place] = TilesUnder(Asked);
		}
		else if (Answer.Round != Round)
		{
			if (Answer.Round < FirstRound || Answer.Round + 1 != Round || IsChanged(AtHand.Under[Place]))
			{
				Answer.Kinds = Find(Asked);
			}
			Answer.Round = Round;
		}
		return Answer.Kinds;
	}

	uint8 FTexelKindCache::Find(uint64 Asked)
	{
		const auto [View, Rect, Margin, bClutOnly] = FQuestion(Asked);
		FKnown& Known = PlaceOf(Asked);
		Known.Round = Round;
		if (Known.Asked != 0 && Known.Seen == Revision)
		{
			if (Known.Set != ReplacedSet)
			{
				Known.Set = ReplacedSet;
				Known.Kinds = KindsDrawn(Known);
			}
			return Known.Kinds;
		}
		constexpr uint32 PageBits = 0xFF;
		constexpr uint32 DepthBits = 3u << 5;
		const bool bDirect = TextureViewPage(View).Depth == ETextureDepth::Direct15;
		if (Known.Asked == 0)
		{
			++Taken;
			Known.Asked = Asked;
			Known.Texels = bClutOnly ? nullptr : &KnownTexels[PackQuestion(View & PageBits, Rect, Margin, false, false)];
			Known.Clut = bDirect ? nullptr : &KnownCluts[View & ~(PageBits & ~DepthBits)];
		}
		if (Known.Texels != nullptr)
		{
			Refresh(*Known.Texels, View, Rect, Margin);
		}
		if (Known.Clut != nullptr)
		{
			Refresh(*Known.Clut, View);
		}
		Known.Seen = Revision;
		Known.Original = bDirect ? (Known.Texels != nullptr ? Known.Texels->Kinds : TexelKinds::Any)
			: KindsOf(Known.Texels != nullptr ? Known.Texels->Used : UsedIndices(*Vram, TextureViewPage(View), FReach(Rect, Margin), true), Known.Clut->Kinds);
		Known.Set = ReplacedSet;
		Known.Kinds = KindsDrawn(Known);
		return Known.Kinds;
	}
}
