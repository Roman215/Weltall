#include "Game/GameRun.h"

#include "Game/GameSession.h"
#include "Media/GameFileIndex.h"
#include "Media/Iso9660.h"
#include "Menu/MenuDeviceFiles.h"
#include "Menu/MenuGameMenus.h"
#include "Story/ExpansionTrials.h"
#include "Story/StoryLibrary.h"

#include <algorithm>
#include <utility>

namespace Weltall
{
	/** The session's drive: a disc it was not given is looked for where the player keeps the discs. */
	class FGameRunDrive final : public IGameDiscDrive
	{
	public:
		explicit FGameRunDrive(FGameRun& InRun) : Run(InRun) {}
		void Seek(int32 Number) override { Run.SeekDisc(Number); }

	private:
		FGameRun& Run;
	};

	void FGameRun::GiveDiscs()
	{
		if (OtherIndex)
		{
			Console->AddDisc(DiscNumberOfRelease(DiscIdentity.Release) == 2 ? 0 : 1, Setup.OtherDisc->Image(), *OtherIndex);
		}
		if (!Drive)
		{
			Drive = std::make_unique<FGameRunDrive>(*this);
		}
		Console->SetDiscDrive(Drive.get());
	}

	std::optional<FError> FGameRun::ReadOtherDisc()
	{
		auto Read = FGameFileIndex::ReadFrom(*Setup.OtherDisc);
		if (!Read)
		{
			return MakeError("the other disc's file index cannot be read: " + Read.Error().Message);
		}
		OtherIndex = std::make_unique<FGameFileIndex>(std::move(*Read));
		return std::nullopt;
	}

	void FGameRun::SeekDisc(int32 Number)
	{
		const std::array<EDiscRelease, 2> Wanted = ReleasesOfDisc(DiscIdentity.Release, static_cast<uint8>(Number + 1));
		if (!DiscSought || OtherIndex || !Console || Wanted[0] == DiscIdentity.Release)
		{
			return;
		}
		const FIso9660* Found = DiscSought(Wanted[0]);
		if (Found == nullptr)
		{
			Found = DiscSought(Wanted[1]);
		}
		if (Found == nullptr)
		{
			return;
		}
		Setup.OtherDisc = Found;
		if (const std::optional<FError> Unread = ReadOtherDisc())
		{
			Report(EReport::Error, "Disc " + std::to_string(Number + 1) + " cannot be used: " + Unread->Message);
			Setup.OtherDisc = nullptr;
			return;
		}
		Console->AddDisc(Number, Found->Image(), *OtherIndex);
		RefreshVoiceDiscs();
		TryExpansions();
		Report(EReport::Note, "Disc " + std::to_string(Number + 1) + " was found where the game asked for it");
	}

	void FGameRun::TryExpansions()
	{
		// A game of the second disc reads its files from the first where it has it, so the first coming later is tried again.
		if (Console->StoryLibrary() == nullptr)
		{
			return;
		}
		ExpansionTrials->Start(*Story, Console->Image(), Console->Index(), Console->Settings().Fixes.Field);
	}

	void FGameRun::SetDiscSought(FDiscSought InDiscSought)
	{
		DiscSought = std::move(InDiscSought);
		RefreshVoiceDiscs();
	}

	void FGameRun::RefreshVoiceDiscs()
	{
		if (!Console)
		{
			return;
		}
		for (const EDiscRelease Candidate : VoiceReleases(DiscIdentity.Release))
		{
			const bool bKnown = std::any_of(VoiceSources.begin(), VoiceSources.end(), [Candidate](const FVoiceSource& Source) { return Source.Release == Candidate; });
			const FIso9660* Found = !bKnown && DiscSought ? DiscSought(Candidate) : nullptr;
			if (Found == nullptr)
			{
				continue;
			}
			auto FileIndex = FGameFileIndex::ReadFrom(*Found);
			if (!FileIndex)
			{
				Report(EReport::Warning, "Voice disc cannot be read: " + FileIndex.Error().Message);
				continue;
			}
			VoiceSources.push_back({Candidate, Found, std::make_unique<FGameFileIndex>(std::move(*FileIndex))});
		}
		for (const FVoiceSource& Source : VoiceSources)
		{
			const bool bJapanese = HasJapaneseVoices(Source.Release);
			Console->AddVoiceDisc(bJapanese ? EVoiceLanguage::Japanese : EVoiceLanguage::English, DiscNumberOfRelease(Source.Release) - 1,
				Source.Disc->Image(), *Source.Index);
		}
	}

	void FGameRun::SetDeviceFiles(IMenuDeviceFiles* InFiles)
	{
		DeviceFiles = InFiles;
		DeviceFilesRevision = InFiles != nullptr ? InFiles->Status().Revision : 0;
		GameMenus->SetDeviceFiles(InFiles);
	}

	void FGameRun::FollowAddedDiscs()
	{
		if (DeviceFiles == nullptr)
		{
			return;
		}
		const FTransferStatus Status = DeviceFiles->Status();
		if (Status.Revision == DeviceFilesRevision)
		{
			return;
		}
		DeviceFilesRevision = Status.Revision;
		if (IsDiscTransfer(Status.Kind) && Status.State == ETransferState::Done)
		{
			RefreshVoiceDiscs();
		}
	}
}
