#include "Textures/TextureModLibrary.h"

#include "Foundation/AssetKey.h"
#include "Graphics/TextureRegion.h"
#include "Graphics/Vram.h"
#include "Textures/PictureKinds.h"
#include "Textures/TexturePictureReading.h"
#include "Textures/TexturePngFiles.h"

#include <algorithm>
#include <chrono>
#include <limits>
#include <string>

namespace Weltall
{
	namespace
	{
		/** Three fighters' frames of an HD pack come to some 350 MiB. */
		constexpr int64 MostCacheBytes = 384LL * 1024 * 1024;
		/** What is kept free for what is asked for while pictures are read ahead. */
		constexpr int64 RoomAhead = 8LL * 1024 * 1024;
		/** How long a picture is out of use before one read ahead may take its place. */
		constexpr std::chrono::seconds LongUnused{30};
		/** The largest picture read ahead, in pixels. */
		constexpr int64 MostPixelsAhead = 4096LL * 4096;
		constexpr std::size_t MostCaptureJobs = 8;
		constexpr std::size_t KeptEntries = 16384;

		template <typename T>
		bool IsDone(const std::future<T>& Job)
		{
			return Job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
		}
	}

	FTextureModLibrary::FTextureModLibrary(FReportLine InReport, const FSurfaceAtlas& InSurfaces) : Reports(InReport), SurfaceAtlas(InSurfaces), Files(InReport) {}

	FTextureModLibrary::~FTextureModLibrary()
	{
		Finish();
	}

	void FTextureModLibrary::Configure(const FTextureModSettings& InSettings)
	{
		if (Settings == InSettings)
		{
			return;
		}
		WaitForCaptures();
		StopAhead();
		FinishDecodes();
		const bool bFound = Settings.bReplacements && Settings.Folder == InSettings.Folder && Settings.PacksOff == InSettings.PacksOff;
		Settings = InSettings;
		Root = CanonicalTextureRoot(Settings.Folder);
		Files.ShowPackKinds(Settings.ShownPackKinds);
		++Configured;
		Loaded.clear();
		CacheBytes = 0;
		if (!Settings.bReplacements)
		{
			Files.Empty();
		}
		else if (!bFound)
		{
			Files.Find(Settings.Folder, Root, Settings.PacksOff);
		}
		Saved.clear();
		if (Settings.bCapture)
		{
			FindOriginals();
		}
	}

	void FTextureModLibrary::FindOriginals()
	{
		for (const uint64 Key : TextureKeysBelow(Settings.Folder / TextureOriginalsFolder))
		{
			Saved.insert(Key);
		}
	}

	void FTextureModLibrary::EvictFor(int64 Incoming)
	{
		while (CacheBytes + Incoming > MostCacheBytes)
		{
			FLoadedPicture* Oldest = nullptr;
			for (auto& [Key, Picture] : Loaded)
			{
				if (Picture.Image && (Oldest == nullptr || Picture.LastUse < Oldest->LastUse))
				{
					Oldest = &Picture;
				}
			}
			if (Oldest == nullptr)
			{
				return;
			}
			CacheBytes -= Oldest->Image->Bytes();
			Oldest->Image.reset();
		}
	}

	void FTextureModLibrary::Keep(uint64 Key, const std::shared_ptr<FTextureModImage>& Image)
	{
		EvictFor(Image->Bytes());
		FLoadedPicture& Entry = Loaded[Key];
		if (Entry.Image)
		{
			CacheBytes -= Entry.Image->Bytes();
		}
		CacheBytes += Image->Bytes();
		Entry.Image = Image;
		Entry.Resident = Image;
		Entry.Width = Image->Width;
		Entry.Height = Image->Height;
		Entry.bFailed = false;
		Entry.LastUse = ++Uses;
		Entry.LastSeen = std::chrono::steady_clock::now();
	}

	bool FTextureModLibrary::LookUp(uint64 Key, int64 MaxPixels, FTextureModLookup& Lookup)
	{
		const auto Found = Loaded.find(Key);
		if (Found == Loaded.end())
		{
			return false;
		}
		FLoadedPicture& Entry = Found->second;
		Entry.LastUse = ++Uses;
		Entry.LastSeen = std::chrono::steady_clock::now();
		Lookup.bPending = Entry.bPending;
		if (Entry.bPending || Entry.bFailed)
		{
			return true;
		}
		if (auto Resident = Entry.Image ? Entry.Image : Entry.Resident.lock())
		{
			Lookup.Image = std::move(Resident);
			return true;
		}
		Lookup.bOverBudget = Entry.Width != 0 && static_cast<int64>(Entry.Width) * Entry.Height > MaxPixels;
		return Lookup.bOverBudget;
	}

	bool FTextureModLibrary::ShowsSurfaces() const
	{
		return Settings.bReplacements && !Settings.bCapture && (Settings.ShownPackKinds & (1u << static_cast<uint32>(EVramUploadKind::Scenery))) != 0 && SurfaceAtlas.MostPixels > 0;
	}

	void FTextureModLibrary::ForgetUnused()
	{
		if (Loaded.size() >= KeptEntries)
		{
			std::erase_if(Loaded, [](const auto& Entry) { return !Entry.second.HoldsImage() && !Entry.second.bPending; });
		}
	}

	void FTextureModLibrary::StartDecode(uint64 Key, std::optional<std::size_t> Sheet, std::function<FTextureModFiles::FDecoded()> Reader, ENeed Need)
	{
		ForgetUnused();
		FLoadedPicture& Entry = Loaded[Key];
		Entry.bPending = true;
		Entry.LastUse = ++Uses;
		if (Sheet)
		{
			const auto Same = std::ranges::find(DecodeJobs, Sheet, &FDecodeJob::Sheet);
			if (Same != DecodeJobs.end())
			{
				Same->Waiting.push_back(Key);
				return;
			}
		}
		DecodeJobs.push_back({Workers.Start([Reader = std::move(Reader)]()
		{
			FTextureModFiles::FDecoded Decoded = Reader();
			if (Decoded.Read.Image)
			{
				FindPictureKinds(*Decoded.Read.Image);
			}
			for (const auto& [Other, Image] : Decoded.Others)
			{
				FindPictureKinds(*Image);
			}
			return Decoded;
		}, Need == ENeed::Now ? EWorkTurn::First : Need == ENeed::Late ? EWorkTurn::Last : EWorkTurn::InOrder), {Key}, Sheet, Need});
		Started += Need != ENeed::Perhaps ? 1 : 0;
	}

	void FTextureModLibrary::StartMaking(uint64 Key, std::function<std::shared_ptr<FTextureModImage>()> Make, ENeed Need)
	{
		StartDecode(Key, std::nullopt, [Key, Make = std::move(Make)]()
		{
			const std::shared_ptr<FTextureModImage> Made = Make();
			return FTextureModFiles::FDecoded{Key, {Made, Made ? Made->Width : 0, Made ? Made->Height : 0, !Made}, {}};
		}, Need);
	}

	void FTextureModLibrary::ReadAhead()
	{
		constexpr std::ptrdiff_t MostAtOnce = 2;
		if (std::ranges::any_of(DecodeJobs, [](const FDecodeJob& Job) { return Job.Need <= ENeed::Soon; }))
		{
			return;
		}
		while (!Ahead.empty() && std::ranges::count(DecodeJobs, ENeed::Perhaps, &FDecodeJob::Need) < MostAtOnce)
		{
			FGroupAhead& Group = Ahead.front();
			if (Group.Next == Group.Mates.size())
			{
				Ahead.pop_front();
				continue;
			}
			const auto Unused = [Before = std::chrono::steady_clock::now() - LongUnused](const auto& Entry) { return Entry.second.Image && Entry.second.LastSeen < Before; };
			if (CacheBytes + RoomAhead > MostCacheBytes && std::ranges::none_of(Loaded, Unused))
			{
				Ahead.clear();
				return;
			}
			const FSpriteFramePacks::FMate Mate = Group.Mates[Group.Next++];
			const auto Known = Loaded.find(Mate.Key);
			if (Known == Loaded.end() || !(Known->second.HoldsImage() || Known->second.bPending || Known->second.bFailed))
			{
				StartMaking(Mate.Key, Files.Frames().MateMaker(Root, Mate, MostPixelsAhead), ENeed::Perhaps);
			}
		}
	}

	void FTextureModLibrary::StopAhead()
	{
		Ahead.clear();
		for (FDecodeJob& Job : DecodeJobs)
		{
			Job.Need = ENeed::Soon;
		}
		FinishDecodes();
	}

	void FTextureModLibrary::TakeDecoded(FDecodeJob& Job)
	{
		const FTextureModFiles::FDecoded Decoded = Job.Result.get();
		for (const auto& [Key, Image] : Decoded.Others)
		{
			const auto Entry = Loaded.find(Key);
			if (Entry == Loaded.end() || !Entry->second.HoldsImage())
			{
				Keep(Key, Image);
			}
		}
		if (Decoded.Read.Image)
		{
			Keep(Decoded.Key, Decoded.Read.Image);
		}
		for (const uint64 Key : Job.Waiting)
		{
			FLoadedPicture& Entry = Loaded[Key];
			Entry.bPending = false;
			if (Entry.HoldsImage())
			{
				continue;
			}
			// Its file failed or was too large; a sheet's other key, the sheet failed.
			const bool bAsked = Key == Decoded.Key;
			Entry.bFailed = !bAsked || Decoded.Read.bFailed;
			Entry.Width = bAsked ? Decoded.Read.Width : 0;
			Entry.Height = bAsked ? Decoded.Read.Height : 0;
		}
	}

	FTextureModLookup FTextureModLibrary::Find(uint64 Key, int32 Width, int32 Height, int64 MaxPixels)
	{
		FTextureModLookup Lookup;
		if (!Settings.bReplacements || !Files.Contains(Key) || LookUp(Key, MaxPixels, Lookup))
		{
			return Lookup;
		}
		StartDecode(Key, Files.SheetOf(Key), Files.Reader(Key, Width, Height, MaxPixels));
		Lookup.bPending = true;
		return Lookup;
	}

	FTextureModLookup FTextureModLibrary::FindPacked(const FVram& Vram, const FTextureRegion& Region, uint64 RegionKey, int64 MaxPixels)
	{
		FTextureModLookup Lookup;
		if (!Settings.bReplacements || Files.Packs().Num() == 0)
		{
			return Lookup;
		}
		std::optional<FBeetleTexturePacks::FCover> Cover = Files.Packs().Cover(Vram, Region, RegionKey);
		if (!Cover)
		{
			return Lookup;
		}
		const uint64 Key = Cover->Key;
		if (LookUp(Key, MaxPixels, Lookup))
		{
			return Lookup;
		}
		StartMaking(Key, Files.Packs().Maker(Root, Vram, Region, std::move(*Cover), MaxPixels));
		Lookup.bPending = true;
		return Lookup;
	}

	void FTextureModLibrary::AddPackedPartRegions(const FVram& Vram, FTextureRegion Region, std::vector<FTextureRegion>& Regions) const
	{
		if (Settings.bReplacements)
		{
			Files.Packs().AddPartRegions(Vram, Region, Regions);
		}
	}

	bool FTextureModLibrary::HasSpriteFrames() const
	{
		return Settings.bReplacements && !Settings.bCapture && Files.Frames().Num() > 0 &&
			(Settings.ShownPackKinds & (1u << static_cast<uint32>(EVramUploadKind::Characters))) != 0;
	}

	FSpriteFrameLookup FTextureModLibrary::FindSpriteFrame(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, int64 MaxPixels)
	{
		FSpriteFrameLookup Found;
		if (!HasSpriteFrames())
		{
			return Found;
		}
		const auto Frame = Files.Frames().Find(Vram, Parts, [this, &Vram](const FTextureRegion& Cell)
		{
			return Files.Count() > 0 && Files.Contains(TextureRegionKey(Vram, Cell));
		});
		if (!Frame)
		{
			return Found;
		}
		Found.Width = Frame->Picture.Right - Frame->Picture.Left;
		Found.Height = Frame->Picture.Bottom - Frame->Picture.Top;
		Found.Corners = Frame->Corners;
		Found.Cuts = Frame->Cuts;
		Found.View = Frame->View;
		FTextureModLookup Lookup;
		if (LookUp(Frame->Key, MaxPixels, Lookup))
		{
			Found.Image = std::move(Lookup.Image);
			Found.bPending = Lookup.bPending;
			const auto Early = std::ranges::find_if(DecodeJobs, [&](const FDecodeJob& Job) { return Lookup.bPending && Job.Need == ENeed::Perhaps && Job.Waiting.front() == Frame->Key; });
			if (Early != DecodeJobs.end())
			{
				Early->Need = ENeed::Now;
				++Started;
			}
			return Found;
		}
		StartMaking(Frame->Key, Files.Frames().Maker(Root, Vram, Parts, *Frame, MaxPixels), ENeed::Now);
		if (Frame->Picture.Group != 0 && std::ranges::find(Ahead, Frame->Picture.Group, &FGroupAhead::Group) == Ahead.end())
		{
			Ahead.push_back({Frame->Picture.Group, Files.Frames().Mates(*Frame)});
		}
		Found.bPending = true;
		return Found;
	}

	bool FTextureModLibrary::HasSurfaces() const
	{
		return Files.Surfaces().Pictures().Num() > 0 && ShowsSurfaces();
	}

	const FWorldMapGroundPictures* FTextureModLibrary::FindWorldGround(uint64 Name, int32 BlocksX, int32 BlocksZ)
	{
		return Files.Surfaces().GroundCount() > 0 && ShowsSurfaces() ? Files.Surfaces().Ground(Name, BlocksX, BlocksZ, Root) : nullptr;
	}

	uint32 FTextureModLibrary::SurfacePageState(const FVram& Vram, uint32 View)
	{
		return Files.Surfaces().PageState(Vram, View, Files.Packs());
	}

	FTextureModLookup FTextureModLibrary::FindSurface(uint32 Number)
	{
		FTextureModLookup Lookup;
		const std::optional<FTextureFile>& File = Files.Surfaces().File(Number);
		if (!File)
		{
			return Lookup;
		}
		const uint64 Key = Files.Surfaces().KeyOf(Number);
		if (LookUp(Key, SurfaceAtlas.MostPixels, Lookup))
		{
			return Lookup;
		}
		StartMaking(Key, [File = *File, Root = Root, Atlas = SurfaceAtlas, Report = Reports]() { return ReadSurfacePicture(Root, File, Atlas, Report); }, ENeed::Late);
		Lookup.bPending = true;
		return Lookup;
	}

	void FTextureModLibrary::CollectDecodes()
	{
		for (std::size_t Index = 0; Index < DecodeJobs.size();)
		{
			if (!IsDone(DecodeJobs[Index].Result))
			{
				++Index;
				continue;
			}
			FDecodeJob Job = std::move(DecodeJobs[Index]);
			DecodeJobs.erase(DecodeJobs.begin() + static_cast<std::ptrdiff_t>(Index));
			TakeDecoded(Job);
		}
		ReadAhead();
	}

	void FTextureModLibrary::WaitFor(ENeed Last, double Seconds)
	{
		const auto Until = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(Seconds));
		for (const FDecodeJob& Job : DecodeJobs)
		{
			if (Job.Need <= Last && Job.Result.wait_until(Until) != std::future_status::ready)
			{
				break;
			}
		}
		CollectDecodes();
	}

	void FTextureModLibrary::FinishDecodes()
	{
		for (const FDecodeJob& Job : DecodeJobs)
		{
			if (Job.Need != ENeed::Perhaps)
			{
				Job.Result.wait();
			}
		}
		CollectDecodes();
	}

	bool FTextureModLibrary::HasCaptureRoom()
	{
		std::erase_if(CaptureJobs, [](const std::future<void>& Job) { return IsDone(Job); });
		return CaptureJobs.size() < MostCaptureJobs;
	}

	void FTextureModLibrary::Capture(uint64 Key, const FImageRgba8& Original)
	{
		if (!NeedsCapture(Key))
		{
			return;
		}
		Saved.insert(Key);
		CaptureJobs.push_back(Workers.Start([File = Settings.Folder / TextureOriginalsFolder / "captured" / (AssetKeyName(Key) + ".png"), Root = Root, Original, Report = Reports]()
		{
			WriteTexturePng(File, Root, Original.Pixels, Original.Width, Original.Height, Report);
		}));
	}

	void FTextureModLibrary::WaitForCaptures()
	{
		for (const std::future<void>& Job : CaptureJobs)
		{
			Job.wait();
		}
		CaptureJobs.clear();
	}

	void FTextureModLibrary::Finish()
	{
		WaitForCaptures();
		StopAhead();
		Workers.Finish();
	}
}
