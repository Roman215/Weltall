#include "Story/ExpansionTrials.h"

#include "Media/CdImage.h"
#include "Media/GameFileIndex.h"
#include "Story/StoryLibrary.h"

#include <chrono>
#include <utility>

namespace Weltall
{
	FExpansionTrials::~FExpansionTrials()
	{
		if (Running.valid())
		{
			Running.wait();
		}
	}

	void FExpansionTrials::Start(FStoryLibrary& InLibrary, const FCdImage& Image, const FGameFileIndex& Index, const FEventOptions& Options)
	{
		if (TriedOn == &Image)
		{
			return;
		}
		if (Running.valid())
		{
			Keep(Running.get());
		}
		Library = &InLibrary;
		TriedOn = &Image;
		std::vector<std::pair<std::string, const FStoryPacks*>> Playable;
		for (const FStoryLibrary::FExpansion& Expansion : InLibrary.Expansions())
		{
			if (Expansion.Packs)
			{
				Playable.emplace_back(Expansion.Mod.Folder, &*Expansion.Packs);
			}
		}
		if (Playable.empty())
		{
			return;
		}
		FCdImage Read = Image;
		Read.SetAssetStore(nullptr);
		Running = std::async(std::launch::async, [Read = std::move(Read), Index, Options, Playable = std::move(Playable)]()
		{
			std::vector<FTried> Tried;
			for (const auto& [Folder, Packs] : Playable)
			{
				Tried.push_back({Folder, TryExpansion(*Packs, Read, Index, Options)});
			}
			return Tried;
		});
	}

	bool FExpansionTrials::Take()
	{
		if (!Running.valid() || Running.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
		{
			return false;
		}
		Keep(Running.get());
		return true;
	}

	void FExpansionTrials::Keep(std::vector<FTried> Tried)
	{
		for (FTried& Expansion : Tried)
		{
			const std::string Folder = "Mods/" + Expansion.Folder;
			if (!Expansion.Trial)
			{
				Report(EReport::Warning, "The Disc 2 expansion in " + Folder + " could not be tried on the disc: " + Expansion.Trial.Error().Message);
				continue;
			}
			for (const std::string& Document : Expansion.Trial->ForAnotherDisc)
			{
				Report(EReport::Warning, "Mods/" + Document + " is written for another disc: the game cannot use it with this one");
			}
			for (const FError& Fault : Expansion.Trial->Faults)
			{
				Report(EReport::Warning, "The Disc 2 expansion in " + Folder + " stops the game at " + Fault.Message);
			}
			if (Expansion.Trial->ForAnotherDisc.empty() && Expansion.Trial->Faults.empty())
			{
				Report(EReport::Note, "The Disc 2 expansion in " + Folder + " fits the disc: each of its documents was tried");
			}
			Library->SetForAnotherDisc(Expansion.Folder, std::move(Expansion.Trial->ForAnotherDisc));
		}
	}
}
