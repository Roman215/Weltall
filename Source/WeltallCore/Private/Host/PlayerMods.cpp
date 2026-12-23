#include "Host/PlayerMods.h"

#include "Foundation/PathText.h"
#include "Game/PlayerSettings.h"
#include "Host/PlayerFolders.h"
#include "Menu/MenuProgram.h"

#include <string>
#include <utility>

namespace Weltall
{
	namespace
	{
		constexpr const char* YesOrNo(bool bYes)
		{
			return bYes ? "yes" : "no";
		}

		constexpr const char* InUseOrNot(bool bInUse)
		{
			return bInUse ? "in use" : "not in use";
		}
	}

	FPlayerMods::FPlayerMods(std::filesystem::path InGames, const FPlayerSettings& Settings, FReportLine InReport)
		: Games(std::move(InGames)), Report(std::move(InReport)), Found(FindMods(Folder())), InUse(Settings.PerfectWorks)
	{
		if (Found.Italian)
		{
			ItalianInUse = Settings.Italian;
			ReportItalian();
		}
		// Both are translations of the script.
		InUse.bEnabled = InUse.bEnabled && Found.PerfectWorks && !ItalianInUse.bEnabled;
		if (Found.PerfectWorks)
		{
			ReportPerfectWorks();
		}
	}

	std::filesystem::path FPlayerMods::Folder() const
	{
		return ModsFolderBeside(Games);
	}

	void FPlayerMods::Tell(EReport Kind, const std::string& Line) const
	{
		if (Report)
		{
			Report(Kind, Line);
		}
	}

	void FPlayerMods::ReportItalian() const
	{
		const auto HasMovies = [this](bool bJapanese) { return Found.Italian->MoviePatch(1, bJapanese) || Found.Italian->MoviePatch(2, bJapanese); };
		Tell(EReport::Note, "The Italian translation's patch found: " + PathText(Found.Italian->Path().filename()) + " (movie patches: English sound "
			+ YesOrNo(HasMovies(false)) + ", Japanese sound " + YesOrNo(HasMovies(true)) + "): " + InUseOrNot(ItalianInUse.bEnabled));
		if (ItalianInUse.bEnabled && InUse.bEnabled)
		{
			Tell(EReport::Note, "Perfect Works Build is not used with the Italian translation");
		}
	}

	void FPlayerMods::ReportPerfectWorks() const
	{
		const FPerfectWorksRelease& Release = *Found.PerfectWorks;
		const std::string Name = "Perfect Works Build " + Release.Version();
		Tell(EReport::Note, Name + " found in " + PathText(Folder()) + ": " + InUseOrNot(InUse.bEnabled));
		if (Release.MovieSubtitles(1) == nullptr && Release.MovieSubtitles(2) == nullptr)
		{
			Tell(EReport::Warning, Name + " gives no movie subtitles Weltall can read");
		}
		if (!Release.KnowsBattleEventCode())
		{
			Tell(EReport::Warning, Name + " changes the battle dialogue's windows in a way Weltall doesn't know: the battles keep the original dialogue");
		}
		if (InUse.bRebalancedParty && !Release.KnowsRebalanceCode())
		{
			Tell(EReport::Warning, Name + " rebalances the party and items with code Weltall doesn't know: the game keeps the original party, items and rules");
		}
		if (InUse.bRebalancedEnemies && !Release.KnowsEnemiesCode())
		{
			Tell(EReport::Warning, Name + " rebalances the enemies with code Weltall doesn't know: the game keeps the original enemies");
		}
		if (InUse.Arena != EArenaRules::Original && !Release.KnowsArenaCode(InUse.Arena, InUse.bScript))
		{
			Tell(EReport::Warning, Name + " rebalances the Battling arena with code Weltall doesn't know: the arena keeps its original gears and rules");
		}
		if (Release.UsesRebalancedParty(InUse))
		{
			Tell(EReport::Note, "Perfect Works Build's rebalanced party and items in use, with its rules");
		}
		if (const EArenaRules Arena = Release.UsesArena(InUse); Arena != EArenaRules::Original)
		{
			Tell(EReport::Note, std::string("Perfect Works Build's arena (") + (Arena == EArenaRules::Expert ? "Expert" : "Basic") + " mode) in use, with its rules");
		}
	}

	void FPlayerMods::GiveTo(const FGameLibrary& Library) const
	{
		if (const std::optional<FError> Error = ApplyMods(Library, Found, InUse, ItalianInUse))
		{
			Tell(EReport::Warning, "The mods' files are not used: " + Error->Message);
		}
	}

	void FPlayerMods::FindAgain()
	{
		FFoundMods Again = FindMods(Folder());
		if (!Found.PerfectWorks && Again.PerfectWorks)
		{
			Found.PerfectWorks = std::move(Again.PerfectWorks);
			Tell(EReport::Note, "Perfect Works Build " + Found.PerfectWorks->Version() + " added in " + PathText(Folder()) + ": offered now, in use from the next start");
		}
		if (!Found.Italian && Again.Italian)
		{
			Found.Italian = std::move(Again.Italian);
			Tell(EReport::Note, "The Italian translation's patch added in " + PathText(Folder()) + ": offered now, in use from the next start");
		}
	}

	std::array<const FPerfectWorksSubtitles*, 2> FPlayerMods::PerfectWorksSubtitles() const
	{
		if (!Found.PerfectWorks)
		{
			return {};
		}
		return {Found.PerfectWorks->MovieSubtitles(1), Found.PerfectWorks->MovieSubtitles(2)};
	}

	FMenuMods FPlayerMods::MenuMods() const
	{
		return {Found.PerfectWorks.has_value(), Found.PerfectWorks ? Found.PerfectWorks->Version() : std::string(), InUse, Found.Italian.has_value(), ItalianInUse};
	}
}
