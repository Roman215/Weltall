#pragma once

#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "Game/BattleSpeedMark.h"
#include "Game/ChapterCardDrawing.h"
#include "Game/TitleMarkDrawing.h"
#include "Input/ButtonGlyphs.h"
#include "Menu/MenuButtonIcons.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace Weltall
{
	class FAchievementBanner;
	class FFieldProgram;
	class FGameSession;
	class FMesFont;
	class FMessageLogScreen;
	class FStateNotice;
	class IDisplayDevice;

	/**
	 * What the port draws over its programs' frames, each in the game's message font from pictures of its own: a chapter's
	 * card, the port's name on the title, the battle speed's mark, what the states' keys told, an achievement unlocked, and the message log. Each is
	 * added to a frame over what it holds, or not where there is nothing to show.
	 */
	class FOverlayDisplay
	{
	public:
		/** Version: the port's, as the title names it. */
		WELTALLCORE_API FOverlayDisplay(IDisplayDevice& Device, std::string InVersion);

		/** The chapter's card the session shows. */
		WELTALLCORE_API void AddChapterCard(const FGameSession& Session, FDisplayFrame& Frame);

		/**
		 * The port's name and version over the title's picture, as bright as it, and that a newer version is out where bNewer
		 * says so; bUnderMenu: over the picture under an open menu.
		 */
		WELTALLCORE_API void AddTitleMark(const FGameSession& Session, const FFieldProgram& Field, bool bNewer, bool bUnderMenu, FDisplayFrame& Frame);

		/** The mark of a battle fought, or the ground walked, faster than the game's pace. */
		WELTALLCORE_API void AddSpeedMark(EBattleSpeed Speed, const FMesFont& Font, FDisplayFrame& Frame);

		WELTALLCORE_API void AddStateNotice(FStateNotice& Notice, const FMesFont& Font, FDisplayFrame& Frame);

		/** An achievement unlocked, over everything but the message log. */
		WELTALLCORE_API void AddAchievementBanner(FAchievementBanner& Banner, const FMesFont& Font, FDisplayFrame& Frame);

		/** The message log while it is open (Log, null while closed), its text's buttons as Glyphs shows them. */
		WELTALLCORE_API void AddMessageLog(FMessageLogScreen* Log, const IButtonGlyphs* Glyphs, FDisplayFrame& Frame);

	private:
		/** A list of a kind's own to fill, over Screen and drawn from its VRAM. */
		std::shared_ptr<FDisplayList> TakeList(FScreenSize Screen, const std::shared_ptr<IDisplayVram>& Vram);

		std::string Version;
		FChapterCardDrawing ChapterCard;
		FTitleMarkDrawing TitleMark;
		FTitleMarkDrawing TitleUpdate;
		FBattleSpeedMarkDrawing SpeedMark;
		FMenuButtonIcons LogIcons;
		std::vector<FTextButtonCell> LogCells;
		std::shared_ptr<IDisplayVram> ChapterCardVram;
		std::shared_ptr<IDisplayVram> TitleMarkVram;
		std::shared_ptr<IDisplayVram> TitleUpdateVram;
		std::shared_ptr<IDisplayVram> SpeedMarkVram;
		std::shared_ptr<IDisplayVram> StateNoticeVram;
		/** The achievement's two lines, then its picture. */
		std::array<std::shared_ptr<IDisplayVram>, 3> BannerVrams;
		std::shared_ptr<IDisplayVram> LogVram;
		std::shared_ptr<IDisplayVram> LogIconVram;
		TDisplayPool<FDisplayList> Lists;
	};
}
