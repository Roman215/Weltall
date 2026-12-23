#include "Scene/FieldSurfaces.h"

#include "Field/FieldScene.h"
#include "Scene/SurfaceDrawing.h"

#include <algorithm>
#include <set>
#include <utility>

namespace Weltall
{
	namespace
	{
		constexpr uint8 SurfaceSemiTransparentCode = 2;
		/** While pictures are still being read, the mesh is made again with those that have come this often at most, in seconds. */
		constexpr double SecondsBetweenMeshes = 0.25;
	}

	void FFieldSurfaces::Empty()
	{
		Pages.clear();
		Files.clear();
		Drawn.clear();
		DrawnPictures.clear();
		bStale = false;
		LastMade = 0.0;
	}

	void FFieldSurfaces::Collect(const FFieldScene& Scene, const FSurfacePictures& Surfaces)
	{
		std::vector<std::optional<const FSurfacePictures::FPart*>> Parts(Scene.Objects.size());
		std::map<uint32, std::size_t> PageOf;
		for (uint32 Index = 0; Index < Scene.Polygons.size(); ++Index)
		{
			const FFieldScenePolygon& Polygon = Scene.Polygons[Index];
			if (!Scene.PrimitiveOf(Polygon).Traits().bTextured || (Polygon.Packet.Code & SurfaceSemiTransparentCode) != 0) continue;
			std::optional<const FSurfacePictures::FPart*>& Part = Parts[Polygon.Object];
			if (!Part) Part = Surfaces.FindPart(FieldSurfacePart(Scene.PartOf(Scene.Objects[Polygon.Object])));
			if (*Part == nullptr || !(*Part)->Has(Polygon.Primitive)) continue;
			const uint32 View = PackTextureView(Polygon.Page, Polygon.Clut);
			const auto [Known, bNew] = PageOf.try_emplace(View, Pages.size());
			if (bNew)
			{
				Pages.emplace_back().View = View;
			}
			Pages[Known->second].Candidates.push_back({Index, Polygon.Primitive, *Part, nullptr});
		}
	}

	void FFieldSurfaces::ChooseFiles(int64 MostPixels)
	{
		struct FUse
		{
			uint32 File = 0;
			int32 Polygons = 0;
			int64 Pixels = 0;
		};
		std::vector<FUse> Uses;
		std::map<uint32, std::size_t> UseOf;
		for (const FPage& Page : Pages)
		{
			for (const FCandidate& Candidate : Page.Candidates)
			{
				if (Candidate.Picture == nullptr) continue;
				const auto [Known, bNew] = UseOf.try_emplace(Candidate.Picture->File, Uses.size());
				if (bNew)
				{
					Uses.push_back({Candidate.Picture->File, 0, static_cast<int64>(Candidate.Picture->Size[0]) * Candidate.Picture->Size[1]});
				}
				++Uses[Known->second].Polygons;
			}
		}
		std::stable_sort(Uses.begin(), Uses.end(), [](const FUse& One, const FUse& Other) { return One.Polygons > Other.Polygons; });
		std::map<uint32, FFile> Kept;
		int64 Left = MostPixels;
		for (const FUse& Use : Uses)
		{
			if (Use.Pixels > Left) continue;
			Left -= Use.Pixels;
			const auto Known = Files.find(Use.File);
			Kept.emplace(Use.File, Known != Files.end() ? Known->second : FFile());
		}
		Files = std::move(Kept);
	}

	bool FFieldSurfaces::Follow(IScenePictures* Packs, const FFieldScene& Scene, bool bNewScene, const FVram& Vram, double Now)
	{
		// A new scene's mesh is made whatever is found for it.
		bInMesh = bInMesh && !bNewScene;
		if (Packs == nullptr || !Packs->HasSurfaces())
		{
			if (!Pages.empty()) Empty();
			return std::exchange(bInMesh, false);
		}
		if (bNewScene || Generation != Packs->Generation())
		{
			Empty();
			Generation = Packs->Generation();
			Collect(Scene, Packs->Surfaces());
			// The mesh keeps the pictures of the packs before until the new ones' are read, if that is soon.
			bStale = bInMesh;
			if (bInMesh) LastMade = Now;
		}
		bool bFound = false;
		for (FPage& Page : Pages)
		{
			const uint32 State = Packs->SurfacePageState(Vram, Page.View);
			if (Page.State == State) continue;
			Page.State = State;
			for (FCandidate& Candidate : Page.Candidates)
			{
				const FSurfacePicture* Picture = FSurfacePictures::Find(*Candidate.Part, Candidate.Number, Page.View, [State](uint32) { return State; });
				bFound |= Picture != Candidate.Picture;
				Candidate.Picture = Picture;
			}
		}
		if (bFound) ChooseFiles(Packs->MostSurfacePixels());
		bStale |= bFound;
		Packs->CollectDecodes();
		bool bPending = false;
		for (auto& [Number, File] : Files)
		{
			if (!File.bPending) continue;
			FTextureModLookup Lookup = Packs->FindSurface(Number);
			File.bPending = Lookup.bPending;
			File.Image = std::move(Lookup.Image);
			bPending |= File.bPending;
			bStale |= File.Image != nullptr;
		}
		if (!bStale || (bPending && Now < LastMade + SecondsBetweenMeshes)) return false;
		bStale = false;
		Drawn.clear();
		DrawnPictures.clear();
		std::set<uint32> Taken;
		for (const FPage& Page : Pages)
		{
			for (const FCandidate& Candidate : Page.Candidates)
			{
				if (Candidate.Picture == nullptr) continue;
				const auto File = Files.find(Candidate.Picture->File);
				if (File == Files.end() || !File->second.Image) continue;
				Drawn.push_back({Candidate.Index, *Candidate.Picture});
				if (Taken.insert(File->first).second) DrawnPictures.push_back({SurfaceDrawing::RegionOf(File->first), File->second.Image});
			}
		}
		if (!bInMesh && Drawn.empty()) return false;
		bInMesh = !Drawn.empty();
		LastMade = Now;
		return true;
	}
}
