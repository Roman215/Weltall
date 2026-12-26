#pragma once

#include "Graphics/Texture.h"
#include "Graphics/Vram.h"

#include <array>
#include <unordered_map>
#include <vector>

namespace Weltall
{
	/**
	 * The kinds of texel a primitive reads, a bit each: what each of a semi-transparent primitive's two passes, its plain
	 * texels and then its blended ones, has to draw, and whether any leave a hole in it.
	 */
	namespace TexelKinds
	{
		inline constexpr uint8 Plain = 1;
		inline constexpr uint8 SemiTransparent = 2;
		inline constexpr uint8 Transparent = 4;
		inline constexpr uint8 Any = Plain | SemiTransparent | Transparent;
	}

	/** The kind a texel's colour draws as: transparent for 0, semi-transparent with bit 15 set, plain otherwise. */
	constexpr uint8 TexelKindOf(uint16 Color)
	{
		return Color == 0 ? TexelKinds::Transparent : (Color & 0x8000) != 0 ? TexelKinds::SemiTransparent : TexelKinds::Plain;
	}

	/** Texels of a page, from the first to the last each way. */
	struct FTexelRect
	{
		uint8 FirstU = 0;
		uint8 FirstV = 0;
		uint8 LastU = 0;
		uint8 LastV = 0;
	};

	/**
	 * The kinds of texel a primitive reading Rect of a page through a CLUT can read: of an indexed page the colours of the
	 * indices within Rect and Margin texels about it (what an upscaling of the texels may take into it), or all the CLUT's
	 * with bClutOnly or a margin that reaches past the page; of a 15-bit page the texels within, Any where they cannot tell.
	 */
	WELTALLCORE_API uint8 TexelKindsWithin(const FVram& Vram, const FTexturePage& Page, const FClutPosition& Clut, const FTexelRect& Rect, int32 Margin,
		bool bClutOnly = false);

	/** The pictures of texture packs that stand for some of a VRAM's texels, as far as the kinds of texel drawn from it go. */
	class IReplacedTexels
	{
	public:
		virtual ~IReplacedTexels() = default;

		/** Another number for each set of pictures there has been, of whatever VRAM; 0 for none. */
		virtual uint64 Set() const = 0;
		/**
		 * The kinds of texel a primitive reading Rect of a view draws from them, and from the view's own texels, whose kinds
		 * Original are, where none stands for those. Filtered, a picture's pixels blend with the ones beside them.
		 */
		virtual uint8 KindsWithin(uint32 View, const FTexelRect& Rect, bool bFiltered, uint8 Original) const = 0;
	};

	/** Some of the indices an indexed page's texels may hold, a bit each. */
	using FTexelIndices = std::array<uint64, 4>;

	/**
	 * TexelKindsWithin's answers for one VRAM as it stands. The indices read and the kinds of the CLUTs' colours are kept apart,
	 * each while VRAM under them stays: a palette that changes every tick has no texel read again. Where pictures of texture
	 * packs stand for the texels, the answers are theirs. A display asks for thousands of polygons in each of its frames, mostly
	 * what it asked in the last: the latest answers are kept at hand, and hold on while uploads leave their texels and colours.
	 */
	class FTexelKindCache
	{
	public:
		/** Answers from now on for Vram and what stands for its texels, which must outlive the questions: what was known of another VRAM is let go. */
		WELTALLCORE_API void Follow(const FVram& InVram, const IReplacedTexels* InReplaced = nullptr);

		/**
		 * TexelKindsWithin of the page and CLUT a packed view (PackTextureView) names; bFiltered as IReplacedTexels takes it. Polygon
		 * is the number of the scene's own polygon that asks, if it is one: the same in every frame, its answers lie in their order.
		 */
		WELTALLCORE_API uint8 Kinds(uint32 View, const FTexelRect& Rect, int32 Margin, bool bClutOnly, bool bFiltered = false, uint32 Polygon = NoPolygon);

		static constexpr uint32 NoPolygon = 0xFFFFFFFF;

		/**
		 * Whether pictures bound since the last Follow make an answer another that was given since VRAM or the pictures last
		 * changed: what was drawn by it is to be made again, by asking again.
		 */
		WELTALLCORE_API bool IsOutdated();

	private:
		static constexpr uint32 Never = 0xFFFFFFFF;

		/** The texels of a rectangle and its margin: the indices they hold, or of a 15-bit page their kinds. */
		struct FTexels
		{
			FTexelIndices Used{};
			uint8 Kinds = 0;
			/** VRAM's revision under them when they were read, and its own when that was last looked at. */
			uint32 Revision = Never;
			uint32 Seen = Never;
		};

		/** A CLUT: which indices hold a colour of each kind, in the order of TexelKinds' bits. */
		struct FClut
		{
			std::array<FTexelIndices, 3> Kinds{};
			uint32 Revision = Never;
			uint32 Seen = Never;
		};

		/** What was asked for, 0 in a free place, and the answer at VRAM's revision Seen. */
		struct FKnown
		{
			uint64 Asked = 0;
			FTexels* Texels = nullptr;
			FClut* Clut = nullptr;
			uint32 Seen = Never;
			/** The kinds of VRAM's own texels, and those of what is drawn, by the set of pictures it was last told by. */
			uint8 Original = TexelKinds::Any;
			uint8 Kinds = TexelKinds::Any;
			uint64 Set = 0;
			/** The round it was last asked in. */
			uint32 Round = 0;
		};

		/** The columns and rows of VRAM's tiles that something lies in, a bit each. */
		struct FTileSpan
		{
			uint64 Columns = 0;
			uint64 Rows = 0;
		};

		/** What of VRAM an answer hangs on. */
		struct FTilesUnder
		{
			FTileSpan Clut = {};
			FTileSpan Texels = {};
			/** Something in the port's rows, which have no tiles: every upload may have been to them. */
			bool bPortRows = false;
		};

		/** An answer at hand: to the question asked last of those that share its place, and the round it was given in. */
		struct FAnswer
		{
			uint64 Asked = 0;
			uint32 Round = 0;
			uint8 Kinds = TexelKinds::Any;
		};

		/** The answers at hand, and apart from them, since it is looked at only after an upload, what of VRAM each hangs on. */
		struct FAnswers
		{
			std::vector<FAnswer> Given;
			std::vector<FTilesUnder> Under;

			void Resize(std::size_t Places);
		};

		/** Whether any of it was written since the round before. */
		bool IsChanged(const FTilesUnder& Under) const;
		/** The answer to a packed question, by all that is known. */
		uint8 Find(uint64 Asked);
		/** What is drawn where Known.Original are the texels' own kinds. */
		uint8 KindsDrawn(const FKnown& Known) const;
		/** Starts a round no earlier answer holds in unasked. */
		void StartOver();
		/** What of VRAM lies under the texels and colours a packed question asks about. */
		static FTilesUnder TilesUnder(uint64 Asked);
		/** The place of what is asked for in the table, or the free one it goes to. */
		FKnown& PlaceOf(uint64 Asked);
		void Refresh(FTexels& Texels, uint32 View, const FTexelRect& Rect, int32 Margin) const;
		void Refresh(FClut& Clut, uint32 View) const;

		const FVram* Vram = nullptr;
		uint32 Lineage = 0;
		uint32 Revision = 0;
		const IReplacedTexels* Replaced = nullptr;
		uint64 ReplacedSet = 0;
		/** Another for each state of VRAM and the pictures answered for; from FirstRound on only uploads have changed it. */
		uint32 Round = 0;
		uint32 FirstRound = 0;
		/** What of VRAM was written since the round before this one, where nothing else has changed since, and which rows hold any of it. */
		FVramTiles Changed{};
		uint64 ChangedRows = 0;
		std::unordered_map<uint64, FTexels> KnownTexels;
		std::unordered_map<uint32, FClut> KnownCluts;
		/** A power of two of places, at most half of them taken: asked for each polygon of a scene. */
		std::vector<FKnown> Table;
		std::size_t Taken = 0;
		/** A power of two of places, each question's one of two beside each other by its hash; and the scene's own polygons', by their numbers. */
		FAnswers Answers;
		FAnswers OfPolygons;
	};
}
