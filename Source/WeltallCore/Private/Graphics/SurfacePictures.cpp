#include "Graphics/SurfacePictures.h"

#include "Graphics/MdlModel.h"
#include "Graphics/PackIndex.h"

#include <algorithm>
#include <unordered_map>

namespace Weltall
{
	namespace
	{
		uint64 HashVertices(const FMdlPart& Part)
		{
			uint64 Hash = PackHashStart;
			for (const FGteVector& Vertex : Part.Vertices)
			{
				for (const int16 Axis : Vertex)
				{
					Hash = PackHashNumber(static_cast<uint16>(Axis), 2, Hash);
				}
			}
			return Hash;
		}

		/** A page an index names: its texture view and its state. */
		struct FListedPage
		{
			uint32 View = 0;
			uint32 State = 0;
		};
	}

	FSurfacePart FieldSurfacePart(const FMdlPart& Part)
	{
		uint64 Hash = HashVertices(Part);
		for (const FMdlPrimitive& Primitive : Part.Primitives)
		{
			Hash = PackHashNumber(static_cast<uint8>(Primitive.Type), 1, Hash);
			for (const uint16 Vertex : Primitive.Vertices)
			{
				Hash = PackHashNumber(Vertex, 2, Hash);
			}
			for (const FMdlUv& Uv : Primitive.Uvs)
			{
				Hash = PackHashNumber(static_cast<uint32>(Uv.U | Uv.V << 8), 2, Hash);
			}
		}
		return {Hash, FSurfacePart::InField, 0};
	}

	FSurfacePart BattleSurfacePart(const FMdlPart& Part, int32 Slot, int32 Bone)
	{
		return {HashVertices(Part), Slot, Bone};
	}

	uint32 AddPagePicture(uint32 State, const FBeetleTextureName& Name, const FBeetleTexturePart& Part)
	{
		constexpr uint32 Prime = 16777619u;
		State = (State ^ Name.Upload ^ Name.Palette) * Prime;
		State = (State ^ static_cast<uint32>(Part.U | Part.V << 8 | Part.Width << 16 | (Part.Height & 0xFF) << 24)) * Prime;
		return State | 1;
	}

	const FSurfacePictures::FPolygon* FSurfacePictures::FSet::Find(uint32 Number) const
	{
		const auto At = std::lower_bound(Polygons.begin(), Polygons.end(), Number, [](const FPolygon& One, uint32 Sought) { return One.Number < Sought; });
		return At != Polygons.end() && At->Number == Number ? &*At : nullptr;
	}

	bool FSurfacePictures::FSet::HasPages() const
	{
		return std::any_of(Polygons.begin(), Polygons.end(), [](const FPolygon& Polygon) { return Polygon.bPage; });
	}

	bool FSurfacePictures::FSet::HasSamePages(const FSet& Other) const
	{
		const auto IsIn = [](const FSet& Set)
		{
			return [&Set](const FPolygon& Polygon)
			{
				const FPolygon* Same = Polygon.bPage ? Set.Find(Polygon.Number) : nullptr;
				return !Polygon.bPage || (Same != nullptr && Same->bPage && Same->View == Polygon.View && Same->State == Polygon.State);
			};
		};
		return std::all_of(Polygons.begin(), Polygons.end(), IsIn(Other)) && std::all_of(Other.Polygons.begin(), Other.Polygons.end(), IsIn(*this));
	}

	bool FSurfacePictures::FPart::Has(uint32 Polygon) const
	{
		return std::any_of(Sets.begin(), Sets.end(), [Polygon](const FSet& Set) { return Set.Find(Polygon) != nullptr; });
	}

	TResult<std::size_t> FSurfacePictures::Add(std::string_view Index)
	{
		std::map<FSurfacePart, FSet> Listed;
		std::unordered_map<std::string_view, uint32> Known;
		const std::size_t Wrong = EachPackLine(Index, [this, &Listed, &Known](std::string_view Line)
		{
			FSurfacePart Part;
			if (!ReadPackNumber(Line, Part.Shape, 16) || !ReadPackNumber(Line, Part.Slot) || !ReadPackNumber(Line, Part.Bone))
			{
				return false;
			}
			const std::string_view File = NextPackWord(Line);
			FSurfacePicture Picture;
			if (File.empty() || !ReadPackNumber(Line, Picture.Axes[0]) || !ReadPackNumber(Line, Picture.Axes[1]) || !ReadPackDecimal(Line, Picture.First[0]) ||
				!ReadPackDecimal(Line, Picture.First[1]) || !ReadPackDecimal(Line, Picture.PixelsPerUnit) || !ReadPackNumber(Line, Picture.Size[0]) ||
				!ReadPackNumber(Line, Picture.Size[1]) || Picture.Axes[0] > 2 || Picture.Axes[1] > 2 || Picture.PixelsPerUnit <= 0.0f || Picture.Size[0] <= 0 ||
				Picture.Size[1] <= 0)
			{
				return false;
			}
			const std::string_view Numbers = NextPackWord(Line);
			std::vector<FListedPage> Pages;
			const bool bPages = EachPackItem(NextPackWord(Line), [&Pages](std::string_view Item)
			{
				const std::size_t Dash = std::min(Item.find('-'), Item.size());
				FListedPage& Page = Pages.emplace_back();
				return Dash < Item.size() && ParsePackNumber(Item.substr(0, Dash), Page.View, 16) && ParsePackNumber(Item.substr(Dash + 1), Page.State, 16);
			});
			std::vector<uint32> PageOf;
			const bool bPageOf = EachPackItem(NextPackWord(Line), [&PageOf, &Pages](std::string_view Item)
			{
				return ParsePackNumber(Item, PageOf.emplace_back()) && PageOf.back() < Pages.size();
			});
			if (Numbers.empty() || !bPages || !bPageOf)
			{
				return false;
			}
			FSet& Set = Listed[Part];
			std::size_t Place = 0;
			if (!EachPackItem(Numbers, [&Set, &Pages, &PageOf, &Place](std::string_view Item)
				{
					FPolygon& Polygon = Set.Polygons.emplace_back();
					Polygon.Picture = static_cast<uint32>(Set.Pictures.size());
					if (Place < PageOf.size())
					{
						Polygon.bPage = true;
						Polygon.View = Pages[PageOf[Place]].View;
						Polygon.State = Pages[PageOf[Place]].State;
					}
					++Place;
					return ParsePackNumber(Item, Polygon.Number);
				}))
			{
				return false;
			}
			const auto [At, bNew] = Known.try_emplace(File, static_cast<uint32>(Files.size()));
			if (bNew)
			{
				Files.emplace_back(File);
			}
			Picture.File = At->second;
			Set.Pictures.push_back(Picture);
			return true;
		});
		if (Wrong != 0)
		{
			return MakeError("its index's line " + std::to_string(Wrong) + " cannot be read");
		}
		std::size_t Added = 0;
		for (auto& [Part, Set] : Listed)
		{
			// A polygon listed twice is drawn from the later picture.
			std::stable_sort(Set.Polygons.begin(), Set.Polygons.end(), [](const FPolygon& One, const FPolygon& Other) { return One.Number < Other.Number; });
			std::vector<FPolygon> Once;
			for (const FPolygon& Polygon : Set.Polygons)
			{
				if (!Once.empty() && Once.back().Number == Polygon.Number)
				{
					Once.back() = Polygon;
				}
				else
				{
					Once.push_back(Polygon);
				}
			}
			Set.Polygons = std::move(Once);
			std::vector<FSet>& Sets = Parts[Part].Sets;
			const auto IsSame = [&Set](const FSet& Other) { return !Other.HasPages() || Other.HasSamePages(Set); };
			if (!Sets.empty() && (!Set.HasPages() || std::any_of(Sets.begin(), Sets.end(), IsSame)))
			{
				continue;
			}
			Added += Set.Pictures.size();
			Sets.push_back(std::move(Set));
		}
		Taken += Added;
		return Added;
	}

	const FSurfacePicture* FSurfacePictures::Find(const FPart& Part, uint32 Polygon, uint32 View, const std::function<uint32(uint32 View)>& StateOf)
	{
		for (const FSet& Set : Part.Sets)
		{
			const FPolygon* Listed = Set.Find(Polygon);
			if (Listed != nullptr && (!Listed->bPage || (Listed->View == View && Listed->State == StateOf(View))))
			{
				return &Set.Pictures[Listed->Picture];
			}
		}
		return nullptr;
	}
}
