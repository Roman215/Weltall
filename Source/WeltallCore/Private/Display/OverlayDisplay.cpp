#include "Display/OverlayDisplay.h"

#include "Display/DisplayDevice.h"
#include "Game/AchievementBanner.h"
#include "Game/ChapterCard.h"
#include "Game/FieldProgram.h"
#include "Game/GameSession.h"
#include "Game/KernelState.h"
#include "Game/MessageLogScreen.h"
#include "Game/StateNotice.h"
#include "Menu/OptionsText.h"

#include <utility>

namespace Weltall
{
	FOverlayDisplay::FOverlayDisplay(IDisplayDevice& Device, std::string InVersion)
		: Version(std::move(InVersion)), ChapterCardVram(Device.MakeVram()), TitleMarkVram(Device.MakeVram()), TitleUpdateVram(Device.MakeVram()),
		  SpeedMarkVram(Device.MakeVram()), StateNoticeVram(Device.MakeVram()), BannerVrams{Device.MakeVram(), Device.MakeVram(), Device.MakeVram()},
		  LogVram(Device.MakeVram()), LogIconVram(Device.MakeVram())
	{
	}

	std::shared_ptr<FDisplayList> FOverlayDisplay::TakeList(FScreenSize Screen, const std::shared_ptr<IDisplayVram>& Vram)
	{
		std::shared_ptr<FDisplayList> List = Lists.Take();
		List->Screen = Screen;
		List->Place = EDisplayPlace::Middle;
		List->Latest.Primitives.clear();
		List->Vram = Vram;
		List->IconVram = nullptr;
		return List;
	}

	void FOverlayDisplay::AddChapterCard(const FGameSession& Session, FDisplayFrame& Frame)
	{
		const std::string Line = Session.ChapterCardLine();
		if (Line.empty() || Session.ChapterCard().Level() <= 0)
		{
			return;
		}
		const std::shared_ptr<FDisplayList> List = TakeList(ChapterCardScreen, ChapterCardVram);
		ChapterCard.Build(Line, Session.ChapterCard().Level(), Session.Text().Font, List->Latest);
		ChapterCardVram->Follow(ChapterCard.Pictures());
		Frame.Layers.emplace_back(FDisplayListPart(List));
	}

	void FOverlayDisplay::AddTitleMark(const FGameSession& Session, const FFieldProgram& Field, bool bNewer, bool bUnderMenu, FDisplayFrame& Frame)
	{
		// The title's map also plays the opening movie after New Game: the mark is the title's alone.
		const FEventContext& Context = Field.Runtime().Context();
		const bool bMovie = Field.Movie() != nullptr || Field.Runtime().LastFrame() == EFieldFrame::Movie;
		if (Context.RunningMap != FKernelState::TitleMap || bMovie)
		{
			return;
		}
		// The mark fades in and out with the title's picture.
		const int32 Strength = FTitleMarkDrawing::Strength(Context.Render, bUnderMenu);
		const auto AddLine = [&](FTitleMarkDrawing& Mark, const std::shared_ptr<IDisplayVram>& Vram, std::string_view Line, int32 Row)
		{
			const std::shared_ptr<FDisplayList> List = TakeList(PlayScreen, Vram);
			Mark.Build(Line, Row, Strength, Session.Text().Font, List->Latest);
			Vram->Follow(Mark.Pictures());
			Frame.Layers.emplace_back(FDisplayListPart(List));
		};
		AddLine(TitleMark, TitleMarkVram, FTitleMarkDrawing::Text(Version), 0);
		if (bNewer)
		{
			AddLine(TitleUpdate, TitleUpdateVram, OptionsText::Updates::OnTitle, 1);
		}
	}

	void FOverlayDisplay::AddSpeedMark(EBattleSpeed Speed, const FMesFont& Font, FDisplayFrame& Frame)
	{
		if (Speed == EBattleSpeed::Normal)
		{
			return;
		}
		const std::shared_ptr<FDisplayList> List = TakeList(BattleSpeedMarkScreen, SpeedMarkVram);
		List->Place = EDisplayPlace::SpeedMark;
		SpeedMark.Build(Speed, Font, List->Latest);
		SpeedMarkVram->Follow(SpeedMark.Pictures());
		Frame.Layers.emplace_back(FDisplayListPart(List));
	}

	void FOverlayDisplay::AddStateNotice(FStateNotice& Notice, const FMesFont& Font, FDisplayFrame& Frame)
	{
		if (!Notice.IsShown())
		{
			return;
		}
		const std::shared_ptr<FDisplayList> List = TakeList(PlayScreen, StateNoticeVram);
		Notice.Build(Font, List->Latest);
		StateNoticeVram->Follow(Notice.Pictures());
		Frame.Layers.emplace_back(FDisplayListPart(List));
	}

	void FOverlayDisplay::AddAchievementBanner(FAchievementBanner& Banner, const FMesFont& Font, FDisplayFrame& Frame)
	{
		static_assert(std::tuple_size_v<decltype(BannerVrams)> == FAchievementBanner::PartCount);
		if (!Banner.IsShown())
		{
			return;
		}
		std::array<FDrawList, FAchievementBanner::PartCount> Parts;
		Banner.Build(Font, Parts);
		for (std::size_t Part = 0; Part < Parts.size(); ++Part)
		{
			if (Parts[Part].Primitives.empty())
			{
				continue;
			}
			const std::shared_ptr<FDisplayList> List = TakeList(PlayScreen, BannerVrams[Part]);
			List->Latest = std::move(Parts[Part]);
			BannerVrams[Part]->Follow(Banner.Pictures(static_cast<int32>(Part)));
			Frame.Layers.emplace_back(FDisplayListPart(List));
		}
	}

	void FOverlayDisplay::AddMessageLog(FMessageLogScreen* Log, const IButtonGlyphs* Glyphs, FDisplayFrame& Frame)
	{
		if (Log == nullptr)
		{
			return;
		}
		const std::shared_ptr<FDisplayList> List = TakeList(PlayScreen, LogVram);
		Log->Build(List->Latest, LogCells);
		if (Glyphs != nullptr && !LogCells.empty())
		{
			LogIcons.ApplyToText(List->Latest, LogCells, *Glyphs);
			LogIconVram->Follow(LogIcons.Pictures());
			List->IconVram = LogIconVram;
		}
		LogVram->Follow(Log->Pictures());
		Frame.Layers.emplace_back(FDisplayListPart(List));
	}
}
