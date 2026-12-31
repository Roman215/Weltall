#pragma once

#include "Foundation/Report.h"
#include "Foundation/Workers.h"
#include "Scene/ScenePictures.h"
#include "Textures/SurfaceAtlas.h"
#include "Textures/TextureModFiles.h"

#include <chrono>
#include <deque>
#include <filesystem>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Weltall
{
	/** Which local textures show, and from where. */
	struct FTextureModSettings
	{
		std::filesystem::path Folder;
		/** Whether the folder's pictures replace the game's. */
		bool bReplacements = false;
		/** Whether the game's own pictures are saved in it as they are drawn. */
		bool bCapture = false;
		/** The kinds of upload whose texture packs' pictures show (bit k for EVramUploadKind k). */
		uint8 ShownPackKinds = 0xFF;
		/** The packs left out, by name (TexturePackOf): none of their files are found. */
		std::vector<std::string> PacksOff;

		bool operator==(const FTextureModSettings&) const = default;
	};

	/**
	 * Local texture replacements and captures in a textures folder, named by the key of the picture they stand for
	 * (TextureRegionKey). Replacements are PNGs anywhere below the folder except its originals folder, their names ending in
	 * the key; originals, exported or captured, are below that one (TextureOriginalsFolder). The pictures of Beetle PSX HW
	 * texture packs below it stand for the uploads they name (FindPacked). Pictures are decoded on threads of its own, many
	 * at once, and arrive at a later Find; those a sprite's frame is drawn among are read ahead when nothing else is. The
	 * game's thread's.
	 */
	class FTextureModLibrary final : public IScenePictures
	{
	public:
		/**
		 * InSurfaces is what the GPU has for packs' whole surfaces (SurfaceAtlasFor); none show without. InReport is called on
		 * any thread.
		 */
		WELTALLCORE_API FTextureModLibrary(FReportLine InReport, const FSurfaceAtlas& InSurfaces);
		/** Finish. */
		WELTALLCORE_API virtual ~FTextureModLibrary() override;

		/** What the GPU has for packs' whole surfaces. */
		const FSurfaceAtlas& AtlasOfSurfaces() const { return SurfaceAtlas; }
		/** How the packs kept outside the game's folders are opened (FLinkedTexturePack), from the next time the pictures are found. */
		void SetLinkedPacks(FOpenLinkedPack Open) { Files.SetLinkedPacks(std::move(Open)); }
		/** Takes the settings. The folder's pictures are found as replacements are switched on, and not again until they were off. */
		WELTALLCORE_API void Configure(const FTextureModSettings& InSettings);
		/** Replacing or capturing. */
		bool IsActive() const { return Settings.bReplacements || Settings.bCapture; }
		bool IsReplacing() const { return Settings.bReplacements; }
		bool IsCapturing() const { return Settings.bCapture; }
		/** What it tells of its files. */
		const FReportLine& Report() const { return Reports; }

		/**
		 * The picture standing for Key, a region Width x Height texels: a picture of any size up to 16 times the region's
		 * each way, decoded once and kept while it is drawn. Pending while it is read, the first time it is asked for and
		 * until it arrives; none when there is none, it fails to load, or it would take more than MaxPixels.
		 */
		WELTALLCORE_API FTextureModLookup Find(uint64 Key, int32 Width, int32 Height, int64 MaxPixels);
		/**
		 * The picture Beetle PSX HW texture packs give a region whose own key is RegionKey: the packs' pictures of the uploads
		 * under it, through its view's palette, each laid where its upload's part lies, the rest the region's own texels. As
		 * Find: made in the background, pending until it arrives; none when no pack has a picture for any part of it.
		 */
		WELTALLCORE_API FTextureModLookup FindPacked(const FVram& Vram, const FTextureRegion& Region, uint64 RegionKey, int64 MaxPixels);
		/** Adds to Regions a region for each part of Region that a Beetle pack has a picture of (FBeetleTexturePacks::AddPartRegions). */
		WELTALLCORE_API void AddPackedPartRegions(const FVram& Vram, FTextureRegion Region, std::vector<FTextureRegion>& Regions) const;

		virtual uint64 Generation() const override { return Configured; }
		/** Not while originals are captured, which the cells of a sprite's parts are. */
		WELTALLCORE_API virtual bool HasSpriteFrames() const override;
		/** None where the textures folder has a picture of a part's own key, either. */
		WELTALLCORE_API virtual FSpriteFrameLookup FindSpriteFrame(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, int64 MaxPixels) override;
		/** Not while originals are captured. */
		WELTALLCORE_API virtual bool HasSurfaces() const override;
		virtual const FSurfacePictures& Surfaces() const override { return Files.Surfaces().Pictures(); }
		WELTALLCORE_API virtual uint32 SurfacePageState(const FVram& Vram, uint32 View) override;
		WELTALLCORE_API virtual FTextureModLookup FindSurface(uint32 File) override;
		WELTALLCORE_API virtual const FWorldMapGroundPictures* FindWorldGround(uint64 Name, int32 BlocksX, int32 BlocksZ) override;
		virtual int64 MostSurfacePixels() const override { return SurfaceAtlas.MostPixels; }
		virtual uint64 DecodesStarted() const override { return Started; }
		virtual void WaitForSpriteFrames() override { WaitFor(ENeed::Now, SpriteFrameWait); }
		/** Waits a part of a frame for the pictures being read, but surfaces' whole ones: small ones arrive at once, large ones later. */
		void WaitForDecodes() { WaitFor(ENeed::Soon, FrameWait); }
		WELTALLCORE_API virtual void CollectDecodes() override;
		/** Waits for the pictures asked for to arrive: they are there for the next Find. Those read ahead are not waited for. */
		WELTALLCORE_API void FinishDecodes();

		/** Whether Key's original is still to be saved: capturing, and no original of it is saved or queued. */
		bool NeedsCapture(uint64 Key) const { return Settings.bCapture && !Saved.contains(Key); }
		/** Whether the queue of background writes takes another. */
		WELTALLCORE_API bool HasCaptureRoom();
		/** Saves an original picture among the originals' captured ones, named by its key, in the background, when NeedsCapture. */
		WELTALLCORE_API void Capture(uint64 Key, const FImageRgba8& Original);
		/** Finishes the small queue of PNG writes. */
		WELTALLCORE_API void WaitForCaptures();
		/** Waits for all that is being read and written and ends its threads, before the program does. */
		WELTALLCORE_API void Finish();

	private:
		/** How long, in seconds, a frame that asked for new pictures waits for them. */
		static constexpr double FrameWait = 0.008;
		/** The same of sprites' frames: a late frame is seen less than a sprite that turns into the game's own for one. */
		static constexpr double SpriteFrameWait = 0.1;

		/** When a picture is needed. */
		enum class ENeed : uint8
		{
			/** A sprite's frame, which shows the game's own pieces until its picture is there. */
			Now,
			Soon,
			/** A whole surface's: large, and seen again and again. */
			Late,
			/** Read ahead: nothing has asked for it. */
			Perhaps,
		};

		struct FLoadedPicture
		{
			std::shared_ptr<const FTextureModImage> Image;
			/** Kept while a renderer holds it, after the cache let it go. */
			std::weak_ptr<const FTextureModImage> Resident;
			int32 Width = 0;
			int32 Height = 0;
			bool bFailed = false;
			/** Being read. */
			bool bPending = false;
			uint64 LastUse = 0;
			/** When that was. */
			std::chrono::steady_clock::time_point LastSeen;

			bool HoldsImage() const { return Image != nullptr || !Resident.expired(); }
		};

		/** A reading in the background, and the keys waiting for it: the pictures of one sheet share one. */
		struct FDecodeJob
		{
			std::future<FTextureModFiles::FDecoded> Result;
			std::vector<uint64> Waiting;
			std::optional<std::size_t> Sheet;
			ENeed Need = ENeed::Soon;
		};

		/** A group of sprites' frames to be read ahead, from Next on. */
		struct FGroupAhead
		{
			uint32 Group = 0;
			std::vector<FSpriteFramePacks::FMate> Mates;
			std::size_t Next = 0;
		};

		void FindOriginals();
		void EvictFor(int64 Incoming);
		/** Keeps a decoded picture in the cache under its key, making room for it first. */
		void Keep(uint64 Key, const std::shared_ptr<FTextureModImage>& Image);
		/** What the cache knows of Key's picture, into Lookup: false when it has to be read. */
		bool LookUp(uint64 Key, int64 MaxPixels, FTextureModLookup& Lookup);
		/** Whether packs' pictures of whole surfaces may show: with the scenery's. */
		bool ShowsSurfaces() const;
		void ForgetUnused();
		/** Reads Key's picture in the background with Reader, or waits for the reading of its sheet already under way. */
		void StartDecode(uint64 Key, std::optional<std::size_t> Sheet, std::function<FTextureModFiles::FDecoded()> Reader, ENeed Need = ENeed::Soon);
		/** As StartDecode, of a picture Make makes. */
		void StartMaking(uint64 Key, std::function<std::shared_ptr<FTextureModImage>()> Make, ENeed Need = ENeed::Soon);
		/** Waits for the pictures needed no later than Last, at most Seconds, and takes in what has arrived. */
		WELTALLCORE_API void WaitFor(ENeed Last, double Seconds);
		/** Reads the next pictures ahead while none that is waited for is being read, and there is room. */
		void ReadAhead();
		/** Reads nothing more ahead, and waits for what is being read. */
		void StopAhead();
		/** Keeps what a reading gave: its pictures, and for a key waiting that it did not give, why. */
		void TakeDecoded(FDecodeJob& Job);

		FReportLine Reports;
		const FSurfaceAtlas SurfaceAtlas;
		FTextureModSettings Settings;
		std::filesystem::path Root;
		uint64 Configured = 0;
		uint64 Uses = 0;
		int64 CacheBytes = 0;
		FTextureModFiles Files;
		/** Originals on disk or queued, which capture leaves alone. */
		std::unordered_set<uint64> Saved;
		std::unordered_map<uint64, FLoadedPicture> Loaded;
		std::vector<std::future<void>> CaptureJobs;
		std::vector<FDecodeJob> DecodeJobs;
		std::deque<FGroupAhead> Ahead;
		uint64 Started = 0;
		/** Last: its work is finished before what is above goes. */
		FWorkers Workers;
	};
}
