#include "Host/PlayerAssets.h"

#include "Foundation/FolderNames.h"
#include "Foundation/PathText.h"
#include "Game/GameTextExport.h"
#include "Game/SaveStore.h"
#include "Host/GameContent.h"
#include "Host/GameDiscs.h"
#include "Host/PlayerFolders.h"
#include "Host/SettingsKeeper.h"
#include "Host/TextModFiles.h"
#include "Sound/DiscMusicWaveExport.h"
#include "Sound/MusicReplacements.h"
#include "Story/Disc2Export.h"
#include "Story/ShareableExpansion.h"
#include "Textures/TextureExport.h"
#include "Textures/TextureModLibrary.h"
#include "Textures/TexturePackChoices.h"

#include <chrono>
#include <utility>

namespace Weltall
{
	namespace
	{
		/** The frames of music a step makes. */
		constexpr uint32 MusicStepFrames = 32768;

		EDiscEdition EditionOf(EDiscRelease Release)
		{
			return IsJapaneseRelease(Release) ? EDiscEdition::Japanese : EDiscEdition::Usa;
		}
	}

	FPlayerAssets::FPlayerAssets(FGameDiscs& InDiscs, const FSettingsKeeper& InSettings, const IGameContent& InContent, FTextureModLibrary& InTextures, FReportLine InReport)
		: Discs(InDiscs), Settings(InSettings), Content(InContent), Textures(InTextures), Report(std::move(InReport))
	{
		GiveToDiscs();
	}

	FPlayerAssets::~FPlayerAssets()
	{
		CancelExport();
		if (Stepping.valid())
		{
			Stepping.wait();
		}
		Textures.WaitForCaptures();
		Textures.FinishDecodes();
	}

	std::filesystem::path FPlayerAssets::Folder() const
	{
		return AssetsFolderBeside(Discs.Games());
	}

	std::filesystem::path FPlayerAssets::ModsFolder() const
	{
		return ModsFolderBeside(Discs.Games());
	}

	std::filesystem::path FPlayerAssets::TexturesFolder() const
	{
		return FolderIgnoringCase(Folder(), "textures");
	}

	std::filesystem::path FPlayerAssets::MusicFolder() const
	{
		return FolderIgnoringCase(Folder(), "music");
	}

	std::filesystem::path FPlayerAssets::TextFolder(EDiscEdition Edition) const
	{
		return FolderIgnoringCase(EditionFolder(Folder(), Edition), "text");
	}

	std::filesystem::path FPlayerAssets::FontFolder(EDiscEdition Edition) const
	{
		return FolderIgnoringCase(EditionFolder(Folder(), Edition), "font");
	}

	void FPlayerAssets::GiveToDiscs()
	{
		bStoresFailed = false;
		const FGameLibrary& Library = Discs.Library();
		for (const EDiscRelease Release : Library.Releases())
		{
			if (Stores.contains(Release))
			{
				continue;
			}
			const FIso9660& Disc = *Library.Find(Release);
			const auto Index = FGameFileIndex::ReadFrom(Disc);
			auto Store = Index ? FDiscAssetStore::Open(Folder(), std::string(DiscReleaseId(Release)), Disc.Image(), *Index) : Index.Error();
			if (!Store)
			{
				bStoresFailed = true;
				Fail(Store.Error().Message);
				continue;
			}
			Disc.Image().SetAssetStore(*Store);
			Stores.emplace(Release, std::move(*Store));
		}
		FollowSettings();
	}

	std::vector<std::string> FPlayerAssets::TexturePacks() const
	{
		return TexturePacksIn(TexturesFolder());
	}

	void FPlayerAssets::ReloadReplacements()
	{
		const FPlayerSettings& Now = Settings.Settings();
		if (!Now.bExternalAssets)
		{
			return;
		}
		Textures.Configure({TexturesFolder(), false, Now.bCaptureTextures, Now.PackKinds.Shown(), ReadPackNames(Now.PacksOff)});
		bFound = false;
		FollowSettings();
	}

	void FPlayerAssets::FollowSettings()
	{
		const FPlayerSettings& Now = Settings.Settings();
		Textures.Configure({TexturesFolder(), Now.bExternalAssets, Now.bCaptureTextures, Now.PackKinds.Shown(), ReadPackNames(Now.PacksOff)});
		// The recordings and messages are found again each time the replacements are switched on.
		if (Now.bExternalAssets && !bFound)
		{
			auto Recordings = FMusicReplacements::Find(MusicFolder());
			if (!Recordings)
			{
				Report(EReport::Warning, "Music replacements: " + Recordings.Error().Message);
			}
			Music = Recordings ? *Recordings : nullptr;
			if (Music)
			{
				Report(EReport::Note, "Music replacements found: " + std::to_string(Music->Count()));
			}
			FindTextMods();
		}
		bFound = Now.bExternalAssets;
		for (const auto& [Release, Store] : Stores)
		{
			Store->SetMusic(Music);
			const FTextMods& Text = TextMods[EditionOf(Release)];
			Store->SetMessages(Text.Messages);
			Store->SetFontSheet(Text.FontSheet);
			Store->SetEnabled(Now.bExternalAssets);
		}
	}

	void FPlayerAssets::FindTextMods()
	{
		TextMods.clear();
		for (const auto& [Release, Store] : Stores)
		{
			const EDiscEdition Edition = EditionOf(Release);
			if (TextMods.contains(Edition))
			{
				continue;
			}
			FTextMods Text;
			const FMesCharacters& Characters = CharactersOf(Edition, Discs.Library().PlayedLanguage());
			Text.FontSheet = FindFontSheet(FontFolder(Edition), Characters, Report);
			Text.Messages = FindMessageOverrides(TextFolder(Edition), Text.FontSheet.get(), Characters, Report);
			TextMods.emplace(Edition, std::move(Text));
		}
	}

	bool FPlayerAssets::StartExport(EAssetExportKind Kind)
	{
		if (IsExporting())
		{
			return false;
		}
		Discs.Rescan();
		GiveToDiscs();
		if (bStoresFailed)
		{
			return false;
		}
		Dumps.clear();
		Background.reset();
		ActiveDump = 0;
		switch (Kind)
		{
		case EAssetExportKind::Textures:
			return StartTextures();
		case EAssetExportKind::Dump:
			return StartDump();
		case EAssetExportKind::Music:
			return StartMusic();
		case EAssetExportKind::Text:
			return StartText();
		case EAssetExportKind::Disc2:
			return StartDisc2();
		case EAssetExportKind::Shareable:
			return StartShared();
		}
		return false;
	}

	EShareableStart FPlayerAssets::StartShareable(std::string_view Expansion, bool bReplace)
	{
		const std::filesystem::path Original = ModsFolder() / TextPath(Expansion);
		std::error_code Error;
		if (!bReplace && std::filesystem::exists(FShareableExpansion::CopyFolder(Original), Error))
		{
			return EShareableStart::CopyThere;
		}
		Shared = Original;
		StartExport(EAssetExportKind::Shareable);
		return EShareableStart::Started;
	}

	void FPlayerAssets::Show(EAssetExportState State)
	{
		Current.State = State;
		++Current.Revision;
	}

	bool FPlayerAssets::Fail(const std::string& Error)
	{
		for (const std::unique_ptr<FDiscAssetExport>& Dump : Dumps)
		{
			Dump->Cancel();
		}
		Show(EAssetExportState::Failed);
		Report(EReport::Error, "Disc assets: " + Error);
		return false;
	}

	bool FPlayerAssets::StartDump()
	{
		Current = {EAssetExportState::Running, EAssetExportKind::Dump, 0, 0, Current.Revision + 1};
		for (const auto& [Release, Store] : Stores)
		{
			auto Dump = Store->Export();
			if (!Dump)
			{
				return Fail(Dump.Error().Message);
			}
			Dumps.push_back(std::move(*Dump));
		}
		if (Dumps.empty())
		{
			Current.State = EAssetExportState::Unavailable;
			return false;
		}
		UpdateDumpProgress();
		Report(EReport::Note, "Dumping disc assets to " + PathText(Folder()));
		return true;
	}

	std::optional<FPlayerAssets::FExportedDisc> FPlayerAssets::ReadDisc(EAssetExportKind Kind, int32 Number)
	{
		Current.Kind = Kind;
		const FIso9660* const Disc = Discs.Library().PlayableDisc(Number);
		if (Disc == nullptr)
		{
			Current = {EAssetExportState::Unavailable, Kind, 0, 0, Current.Revision + 1};
			return std::nullopt;
		}
		auto Index = FGameFileIndex::ReadFrom(*Disc);
		if (!Index)
		{
			Fail(Index.Error().Message);
			return std::nullopt;
		}
		return FExportedDisc{Disc, std::move(*Index)};
	}

	std::optional<FPlayerAssets::FExportedDisc> FPlayerAssets::ReadUsaDisc(EAssetExportKind Kind, int32 Number)
	{
		if (Discs.Library().PlayedEdition() == EDiscEdition::Japanese)
		{
			Current = {EAssetExportState::Unavailable, Kind, 0, 0, Current.Revision + 1};
			return std::nullopt;
		}
		return ReadDisc(Kind, Number);
	}

	bool FPlayerAssets::StartBackground(EAssetExportKind Kind, uint64 Total, FBackgroundExport Export, const std::string& Line)
	{
		Background = std::move(Export);
		Current = {EAssetExportState::Running, Kind, 0, Total, Current.Revision + 1};
		Report(EReport::Note, Line);
		return true;
	}

	bool FPlayerAssets::StartMusic()
	{
		const std::optional<FExportedDisc> From = ReadDisc(EAssetExportKind::Music, 1);
		if (!From)
		{
			return false;
		}
		auto Opened = FDiscMusicWaveExport::Open(*From->Disc, From->Index, MusicFolder());
		if (!Opened)
		{
			return Fail(Opened.Error().Message);
		}
		const std::shared_ptr<FDiscMusicWaveExport> Job = std::move(*Opened);
		return StartBackground(EAssetExportKind::Music, Job->Status().TotalSongs, {[Job]() { return Job->Step(MusicStepFrames); },
			[Job]() -> uint64 { return Job->Status().CompletedSongs; }, "Music WAVs exported to " + PathText(Folder()), {}}, "Exporting music WAVs to " + PathText(Folder()));
	}

	bool FPlayerAssets::StartTextures()
	{
		const std::optional<FExportedDisc> From = ReadDisc(EAssetExportKind::Textures, 1);
		if (!From)
		{
			return false;
		}
		auto Opened = FTextureExport::Open(*From->Disc, From->Index, TexturesFolder(), Report);
		if (!Opened)
		{
			return Fail(Opened.Error().Message);
		}
		const std::shared_ptr<FTextureExport> Job = std::move(*Opened);
		return StartBackground(EAssetExportKind::Textures, Job->TotalItems(), {[Job]() { return Job->Step(); }, [Job]() -> uint64 { return Job->CompletedItems(); },
			"Textures exported to " + PathText(Folder()), {}}, "Exporting textures to " + PathText(TexturesFolder()));
	}

	bool FPlayerAssets::StartText()
	{
		const std::optional<FExportedDisc> From = ReadDisc(EAssetExportKind::Text, 1);
		if (!From)
		{
			return false;
		}
		const EDiscEdition Edition = Discs.Library().PlayedEdition();
		auto Opened = FGameTextExport::Open(*From->Disc, From->Index, TextFolder(Edition), FontFolder(Edition));
		if (!Opened)
		{
			return Fail(Opened.Error().Message);
		}
		const std::shared_ptr<FGameTextExport> Job = std::move(*Opened);
		return StartBackground(EAssetExportKind::Text, static_cast<uint64>(Job->TotalFiles()), {[Job]() { return Job->Step(); },
			[Job]() { return static_cast<uint64>(Job->CompletedFiles()); }, "Text and font exported to " + PathText(Folder()),
			[this, Job, Edition]() { SaveFontSheetPicture(FontFolder(Edition), Job->FontPicture(), Report); }}, "Exporting text to " + PathText(TextFolder(Edition)));
	}

	bool FPlayerAssets::StartDisc2()
	{
		const std::optional<FExportedDisc> From = ReadUsaDisc(EAssetExportKind::Disc2, 2);
		if (!From)
		{
			return false;
		}
		const std::filesystem::path Into = ModsFolder() / TextPath(FDisc2Export::Folder);
		auto Opened = FDisc2Export::Open(*From->Disc, From->Index, Into);
		if (!Opened)
		{
			return Fail(Opened.Error().Message);
		}
		const std::shared_ptr<FDisc2Export> Job = std::move(*Opened);
		return StartBackground(EAssetExportKind::Disc2, static_cast<uint64>(Job->TotalFiles()), {[Job]() { return Job->Step(); },
			[Job]() { return static_cast<uint64>(Job->CompletedFiles()); }, "Disc 2 exported to " + PathText(Into), {}}, "Exporting Disc 2 to " + PathText(Into));
	}

	bool FPlayerAssets::StartShared()
	{
		// The disc a game of the second disc reads its files from: the first where the player has it, which holds every map.
		const std::optional<FExportedDisc> From = ReadUsaDisc(EAssetExportKind::Shareable, Discs.Library().PlayableDisc(1) != nullptr ? 1 : 2);
		if (!From)
		{
			return false;
		}
		const TResult<FStoryPacks> Port = ReadStory(Content);
		if (!Port)
		{
			return Fail(Port.Error().Message);
		}
		auto Opened = FShareableExpansion::Open(*From->Disc, From->Index, *Port, Shared);
		if (!Opened)
		{
			return Fail(Opened.Error().Message);
		}
		const std::shared_ptr<FShareableExpansion> Job = std::move(*Opened);
		const auto Step = [Job]() -> TResult<bool>
		{
			auto Stepped = Job->Step();
			return Stepped ? Stepped : MakeError("Make shareable: " + Stepped.Error().Message);
		};
		return StartBackground(EAssetExportKind::Shareable, static_cast<uint64>(Job->TotalFiles()), {Step, [Job]() { return static_cast<uint64>(Job->CompletedFiles()); },
			"The Disc 2 expansion's shareable copy written to " + PathText(FShareableExpansion::CopyFolder(Shared)), {}},
			"Making the Disc 2 expansion in " + PathText(Shared) + " shareable");
	}

	void FPlayerAssets::CancelExport()
	{
		if (Current.State != EAssetExportState::Running)
		{
			return;
		}
		for (const std::unique_ptr<FDiscAssetExport>& Dump : Dumps)
		{
			Dump->Cancel();
		}
		// A step under way ends first (TickBackground).
		if (!Stepping.valid())
		{
			Background.reset();
		}
		Show(EAssetExportState::Cancelled);
	}

	void FPlayerAssets::UpdateDumpProgress()
	{
		uint64 Done = 0;
		uint64 Total = 0;
		for (const std::unique_ptr<FDiscAssetExport>& Dump : Dumps)
		{
			Done += Dump->Status().CompletedBytes;
			Total += Dump->Status().TotalBytes;
		}
		if (Done != Current.Completed || Total != Current.Total)
		{
			Current.Completed = Done;
			Current.Total = Total;
			++Current.Revision;
		}
	}

	void FPlayerAssets::TickBackground()
	{
		if (!Stepping.valid())
		{
			Stepping = Worker.Start(Background->Step);
			return;
		}
		if (Stepping.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
		{
			return;
		}
		const TResult<bool> Stepped = Stepping.get();
		if (Current.State != EAssetExportState::Running)
		{
			Background.reset();
			return;
		}
		if (!Stepped)
		{
			Background.reset();
			Fail(Stepped.Error().Message);
			return;
		}
		if (const uint64 Done = Background->Completed(); Current.Completed != Done)
		{
			Current.Completed = Done;
			++Current.Revision;
		}
		if (*Stepped)
		{
			const FBackgroundExport Export = std::move(*Background);
			Background.reset();
			if (Export.Finish)
			{
				Export.Finish();
			}
			Show(EAssetExportState::Complete);
			Report(EReport::Note, Export.Done);
		}
	}

	void FPlayerAssets::TickDump()
	{
		if (ActiveDump >= Dumps.size())
		{
			return;
		}
		const auto Stepped = Dumps[ActiveDump]->Step();
		if (!Stepped)
		{
			Fail(Stepped.Error().Message);
			return;
		}
		UpdateDumpProgress();
		if (*Stepped && ++ActiveDump == Dumps.size())
		{
			Show(EAssetExportState::Complete);
			Report(EReport::Note, "Disc assets dumped to " + PathText(Folder()));
		}
	}

	void FPlayerAssets::Tick()
	{
		if (!IsExporting())
		{
			return;
		}
		if (Background)
		{
			TickBackground();
		}
		else
		{
			TickDump();
		}
	}
}
