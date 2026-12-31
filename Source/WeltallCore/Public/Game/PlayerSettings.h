#pragma once

#include "Battle/BattleEventOptions.h"
#include "Battle/BattleMessageBoxes.h"
#include "Battle/BattleRuleOptions.h"
#include "Battle/Show/BattleShowOptions.h"
#include "Battling/BattlingOptions.h"
#include "Field/EventContext.h"
#include "Field/FieldCameraOffsets.h"
#include "WorldMap/WorldMapCameraOffsets.h"
#include "Field/FieldRenderOptions.h"
#include "Foundation/Types.h"
#include "Game/BattleSpeed.h"
#include "Game/CardAnimation.h"
#include "Game/GameBalance.h"
#include "Game/SaveLoad.h"
#include "Game/WeightUnit.h"
#include "Graphics/VramUploads.h"
#include "Input/ControlBindings.h"
#include "Menu/MenuLanguage.h"
#include "Menu/MenuOptions.h"
#include "Mods/ExpansionMods.h"
#include "Mods/ItalianPatch.h"
#include "Mods/PerfectWorks.h"
#include "Media/DiscLanguage.h"
#include "Media/VoiceLanguage.h"
#include "Presentation/DisplayOptions.h"
#include "Sound/GameSoundSession.h"
#include "Sound/SoundVolumes.h"
#include "Text/MesWindow.h"
#include "WorldMap/WorldMapOptions.h"

#include <string>
#include <string_view>

namespace Weltall
{
	/** The fixes of the original's broken effects: each on unless the original's behavior is asked for. */
	struct FGameFixes
	{
		FEventOptions Field;
		FFieldMusicOptions Music;
		FSoundDriverOptions SoundDriver;
		FSaveLoadOptions Load;
		FMenuOptions Menu;
		FBattleRuleOptions BattleRules;
		FBattleEventOptions BattleEvents;
		FBattleShowOptions BattleShow;
		FWorldMapOptions WorldMap;
		FBattlingOptions Battling;
	};

	/**
	 * Everything the player chooses, kept between sessions: the fixes, the window, how the field is drawn,
	 * the sound's output, the player's framing of the field and the controls. The game's systems read
	 * their options from it.
	 */
	/** Which kinds of picture a texture pack shows; every kind until the player hides one. */
	struct FTexturePackKinds
	{
		bool bText = true;
		bool bPortraits = true;
		bool bMenusAndHud = true;
		bool bCharacters = true;
		bool bScenery = true;
		bool bModelsAndEffects = true;

		/** Bit k for EVramUploadKind k a pack shows: Other always. */
		WELTALLCORE_API uint8 Shown() const;

		bool operator==(const FTexturePackKinds&) const = default;
	};

	struct FPlayerSettings
	{
		/**
		 * The folder the player chose, besides Games, for the game to read disc images from where they lie (ChosenDiscFolder
		 * reads it): empty for Games alone. The host keeps it: the options screen never changes it.
		 */
		std::string DiscFolder;
		/** The language whose discs play from the next start where they are there. */
		EDiscLanguage GameLanguage = EDiscLanguage::Automatic;
		/** The language of the port's own words. */
		EMenuLanguageChoice MenuLanguage = EMenuLanguageChoice::Automatic;
		FGameFixes Fixes;
		FDisplayOptions Display;
		FFieldRenderOptions Field;
		ESoundOutput SoundOutput = ESoundOutput::Stereo;
		FSoundVolumes Volumes;
		EVoiceLanguage VoiceLanguage = EVoiceLanguage::Automatic;
		EMovieSubtitles MovieSubtitles = EMovieSubtitles::Automatic;
		EMovieSubtitleSource MovieSubtitleSource = EMovieSubtitleSource::Automatic;
		/** Read replacements from the Assets folder, falling back to the discs for absent files. */
		bool bExternalAssets = false;
		/** Save original texture pages as PNG files when they are first drawn. */
		bool bCaptureTextures = false;
		FTexturePackKinds PackKinds;
		/**
		 * The texture packs the player turned off, by their names in the list of mods (FModItem::Name), as one line
		 * (ReadPackNames): none of their pictures show. Empty for every pack on.
		 */
		std::string PacksOff;
		FFieldCameraOffsets Camera = FFieldCameraOffsets::Defaults();
		/** The player's framing of the world map. */
		FWorldMapCameraOffsets WorldMapCamera;
		/** A chapter's title card is shown as the chapter begins. */
		bool bChapterCards = true;
		/** Whether saving or loading from the File menu shows the memory card's gauge and effects, and for how long. */
		ECardAnimation CardAnimation = ECardAnimation::Off;
		/** What the Status screen shows a character's weight in. */
		EWeightUnit WeightUnit = EWeightUnit::Pounds;
		/** How fast messages are typed: twice the original's until the player chooses. */
		EMesTextSpeed TextSpeed = EMesTextSpeed::Double;
		/** The boxes of the messages in scripted battles. */
		EBattleMessageBoxes BattleMessageBoxes = EBattleMessageBoxes::Original;
		/** Whether a page of dialogue that waits for the button goes on by itself, and how soon: off, as the original. */
		EMesAutoAdvance AutoAdvance = EMesAutoAdvance::Off;
		/** How fast battles are fought, which L1 and R1 step during one. */
		EBattleSpeed BattleSpeed = EBattleSpeed::Normal;
		/** The player's changes to the game's balance: rewards and how often battles come. */
		FGameBalance Balance;
		/** Offers Member Change from the player's menu, retaining the story's availability and locks. */
		bool bPartyChangeAnywhere = false;
		/** Whether the title's New Game offers a New Game+ without a clear save too, nothing carried over then. */
		bool bNewGamePlusAnyTime = false;
		/** What the game takes from Perfect Works Build where the player has it, from the game's next start. */
		FPerfectWorksOptions PerfectWorks;
		/** What the game takes from SadNES cITy's Italian translation where the player has its patch, from the next start. */
		FItalianOptions Italian;
		/** Whether the Disc 2 expansions of the Mods folder are played, and which the second disc's question offers. */
		FExpansionOptions Expansions;
		/** Whether the port asks for its newest release each time it starts. */
		bool bCheckForUpdates = true;
		/** Whether an achievement unlocked is shown over the game, and whether it is heard. */
		bool bAchievementMessages = true;
		bool bAchievementSound = true;
		FControlBindings Controls = FControlBindings::Defaults();
	};

	/**
	 * The settings as text, one "key = value" a line, every key in a fixed order. A setting whose value
	 * is its default is written too, so the text lists every choice there is.
	 */
	WELTALLCORE_API std::string WritePlayerSettings(const FPlayerSettings& Settings);

	/**
	 * The settings a text keeps: a key it lacks, or whose value it cannot read, takes its default; keys
	 * it does not know and lines that are not settings are passed over.
	 */
	WELTALLCORE_API FPlayerSettings ReadPlayerSettings(std::string_view Text);
}
