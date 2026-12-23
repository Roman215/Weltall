#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/BeetleTextureNames.h"
#include "Graphics/Gte.h"

#include <array>
#include <compare>
#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	struct FMdlPart;

	/**
	 * A model's part as the HD packs that hold floors and walls drawn whole know it (Xenogears HD's "xhd_ground"): by the
	 * digest of its shape, and in a battle by its object's slot and its bone too.
	 */
	struct FSurfacePart
	{
		uint64 Shape = 0;
		int32 Slot = InField;
		int32 Bone = 0;

		static constexpr int32 InField = -1;
		auto operator<=>(const FSurfacePart&) const = default;
	};

	/** A field model's part: its vertices, and each polygon's kind, corners and texels. */
	WELTALLCORE_API FSurfacePart FieldSurfacePart(const FMdlPart& Part);
	/** The part a battle's object draws as its bone Bone: its vertices. */
	WELTALLCORE_API FSurfacePart BattleSurfacePart(const FMdlPart& Part, int32 Slot, int32 Bone);

	/**
	 * The state of a texture page as those packs note what a surface was drawn from: its uploads' parts that have a picture
	 * (BeetleTextureParts of the whole view), each added to the state of those before it, the name being the one its
	 * picture was found by; 0 for a page without pictures.
	 */
	WELTALLCORE_API uint32 AddPagePicture(uint32 State, const FBeetleTextureName& Name, const FBeetleTexturePart& Part);

	/** A picture polygons of a part share, laid on a plane along two axes of the part's own space. */
	struct FSurfacePicture
	{
		/** Its number among the pack's files (FSurfacePictures::File). */
		uint32 File = 0;
		/** The axes the picture's columns and rows run along, and where on them its first lies. */
		std::array<uint8, 2> Axes{};
		std::array<float, 2> First{};
		float PixelsPerUnit = 0.0f;
		/** The size of its file's picture, which other surfaces' may lie on too, in pixels. */
		std::array<int32, 2> Size{};

		/** Where a vertex, as the model holds it, lies on the file's picture: shares of its width and height. */
		std::array<float, 2> Place(const FGteVector& Vertex) const
		{
			return {(static_cast<float>(Vertex[Axes[0]]) - First[0]) * PixelsPerUnit / static_cast<float>(Size[0]),
				(static_cast<float>(Vertex[Axes[1]]) - First[1]) * PixelsPerUnit / static_cast<float>(Size[1])};
		}
	};

	/** The pictures packs hold of models' surfaces, by the parts and the numbers of their polygons. */
	class FSurfacePictures
	{
	private:
		/** A polygon's picture, by its number in its set, and the page it was drawn from. */
		struct FPolygon
		{
			uint32 Number = 0;
			uint32 Picture = 0;
			bool bPage = false;
			uint32 View = 0;
			uint32 State = 0;
		};

		/** A part's pictures as drawn from one state of its pages, the polygons in the order of their numbers. */
		struct FSet
		{
			std::vector<FSurfacePicture> Pictures;
			std::vector<FPolygon> Polygons;

			WELTALLCORE_API const FPolygon* Find(uint32 Number) const;
			bool HasPages() const;
			bool HasSamePages(const FSet& Other) const;
		};

	public:
		/** What packs have of a part. */
		class FPart
		{
		public:
			/** Whether a picture holds the polygon, whatever the state of its page. */
			WELTALLCORE_API bool Has(uint32 Polygon) const;

		private:
			friend class FSurfacePictures;
			std::vector<FSet> Sets;
		};

		/**
		 * Takes the pictures a map's or a stage's index lists, a line each: "<shape> <slot> <bone> <file> <axis> <axis> <first>
		 * <first> <pixels per unit> <width> <height> <polygons> [<pages> <page of each polygon>]", the lists' items between
		 * commas and a page "<texture view>-<state>"; '#' begins a comment. A part an earlier index has keeps its pictures,
		 * and takes these beside them where they were drawn from pages in another state. How many it took, or what is wrong.
		 */
		WELTALLCORE_API TResult<std::size_t> Add(std::string_view Index);

		std::size_t Num() const { return Taken; }
		/** A picture's file as its index names it; an index's files follow those of the indexes before it. */
		const std::string& File(uint32 Number) const { return Files[Number]; }
		std::size_t FileCount() const { return Files.size(); }

		/** Null where no pack has any of it; it stays where it is. */
		const FPart* FindPart(const FSurfacePart& Part) const
		{
			const auto Found = Parts.find(Part);
			return Found != Parts.end() ? &Found->second : nullptr;
		}
		/**
		 * The picture polygon Polygon of the part is drawn from while its texels are read through texture view View
		 * (PackTextureView), StateOf giving a view's state (AddPagePicture); null where no pack has one of it as it is now.
		 */
		WELTALLCORE_API static const FSurfacePicture* Find(const FPart& Part, uint32 Polygon, uint32 View, const std::function<uint32(uint32 View)>& StateOf);

	private:
		std::map<FSurfacePart, FPart> Parts;
		std::vector<std::string> Files;
		std::size_t Taken = 0;
	};
}
