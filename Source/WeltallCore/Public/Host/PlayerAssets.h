#pragma once

#include "Foundation/Report.h"
#include "Foundation/Result.h"
#include "Foundation/Workers.h"
#include "Media/DiscAssets.h"
#include "Media/DiscIdentification.h"
#include "Media/GameFileIndex.h"
#include "Menu/MenuAssetPages.h"

#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Weltall
{
	class FGameDiscs;
	class FIso9660;
	class FMesFontSheet;
	class FMessageOverrides;
	class FMusicReplacements;
	class FSettingsKeeper;
	class FTextureModLibrary;
	class IGameContent;

	/**
	 * Disc exports and replacements in Assets beside the player's Games folder: textures, music recordings, messages, a font
	 * sheet and the discs' own files, in use as the settings say. One export runs at a time, a step at each Tick or on a
	 * thread of its own. The game's thread's.
	 */
	class FPlayerAssets final : public IMenuAssets
	{
	public:
		/** What is given must outlive it. The assets go to the discs found so far, as the settings choose now. */
		WELTALLCORE_API FPlayerAssets(FGameDiscs& InDiscs, const FSettingsKeeper& InSettings, const IGameContent& InContent, FTextureModLibrary& InTextures, FReportLine InReport);
		/** Stops the export that runs and waits for what is being read and written. */
		WELTALLCORE_API ~FPlayerAssets() override;

		/** The Assets folder, as the player made it. */
		WELTALLCORE_API std::filesystem::path Folder() const;

		/** The assets given to the discs found since, after the discs were looked for again. */
		WELTALLCORE_API void GiveToDiscs();
		/** The settings changed. */
		WELTALLCORE_API void FollowSettings();
		/** The replacements found again, as External assets switched off and on: after a pack was added or removed. */
		WELTALLCORE_API void ReloadReplacements();

		/** Goes on with the export that runs: each frame, while IsExporting. */
		WELTALLCORE_API void Tick();
		bool IsExporting() const { return Current.State == EAssetExportState::Running || Stepping.valid(); }

		FMenuAssetProgress Progress() const override { return Current; }
		WELTALLCORE_API bool StartExport(EAssetExportKind Kind) override;
		WELTALLCORE_API EShareableStart StartShareable(std::string_view Expansion, bool bReplace) override;
		WELTALLCORE_API void CancelExport() override;
		WELTALLCORE_API std::vector<std::string> TexturePacks() const override;

	private:
		/** An export that steps on a thread of its own. */
		struct FBackgroundExport
		{
			std::function<TResult<bool>()> Step;
			std::function<uint64()> Completed;
			/** What it says once it is done, and what is left to do then. */
			std::string Done;
			std::function<void()> Finish;
		};

		/** A disc an export reads, and its files' index. */
		struct FExportedDisc
		{
			const FIso9660* Disc = nullptr;
			FGameFileIndex Index;
		};

		std::filesystem::path TexturesFolder() const;
		std::filesystem::path MusicFolder() const;
		/** An edition's text and font: its messages' ids and its font's characters are its own. */
		std::filesystem::path TextFolder(EDiscEdition Edition) const;
		std::filesystem::path FontFolder(EDiscEdition Edition) const;
		std::filesystem::path ModsFolder() const;

		/** The messages and font sheet of each edition there are discs of, found again. */
		void FindTextMods();

		/** Shows Error as the export's end; false. */
		bool Fail(const std::string& Error);
		void Show(EAssetExportState State);
		void UpdateDumpProgress();
		bool StartDump();
		bool StartMusic();
		bool StartTextures();
		bool StartText();
		/** Export Disc 2, into the Mods folder (the Modding page's). */
		bool StartDisc2();
		/** Make shareable of the expansion in Shared, beside it in the Mods folder (the Modding page's). */
		bool StartShared();
		/** Disc Number and its index for an export of this kind; none, the export unavailable or failed, without them. */
		std::optional<FExportedDisc> ReadDisc(EAssetExportKind Kind, int32 Number);
		/** The same for what is made for the USA version alone, the Disc 2 expansions: unavailable with the Japanese version. */
		std::optional<FExportedDisc> ReadUsaDisc(EAssetExportKind Kind, int32 Number);
		bool StartBackground(EAssetExportKind Kind, uint64 Total, FBackgroundExport Export, const std::string& Line);
		void TickBackground();
		void TickDump();

		FGameDiscs& Discs;
		const FSettingsKeeper& Settings;
		const IGameContent& Content;
		FTextureModLibrary& Textures;
		FReportLine Report;

		std::map<EDiscRelease, std::shared_ptr<FDiscAssetStore>> Stores;
		bool bStoresFailed = false;
		/** The music recordings every disc's store reads and its edition's messages and font sheet, found when external assets were last switched on. */
		std::shared_ptr<const FMusicReplacements> Music;
		struct FTextMods
		{
			std::shared_ptr<const FMessageOverrides> Messages;
			std::shared_ptr<const FMesFontSheet> FontSheet;
		};
		std::map<EDiscEdition, FTextMods> TextMods;
		bool bFound = false;

		std::vector<std::unique_ptr<FDiscAssetExport>> Dumps;
		std::size_t ActiveDump = 0;
		std::optional<FBackgroundExport> Background;
		std::future<TResult<bool>> Stepping;
		/** The expansion's folder Make shareable copies. */
		std::filesystem::path Shared;
		FMenuAssetProgress Current;
		/** Last: its work is finished before what is above goes. */
		FWorkers Worker;
	};
}
