#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Game/SaveLoad.h"
#include "Input/ButtonGlyphs.h"
#include "Input/PadState.h"
#include "Media/VoiceLanguage.h"
#include "Menu/MenuOptions.h"
#include "Menu/MenuPrimitive.h"
#include "Menu/MenuTask.h"
#include "Mods/ExpansionMods.h"
#include "Mods/ItalianPatch.h"
#include "Mods/PerfectWorks.h"
#include "Presentation/DisplayOptions.h"
#include "Text/MesWindow.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	class FCdImage;
	class FGameFileIndex;
	class FGameState;
	class FGearShopModel;
	class FKernelPad;
	struct FKernelState;
	class FMenuModule;
	class FMenuResources;
	class FPsxRandom;
	struct FPlayerSettings;
	class FSaveStore;
	class FStoryWayBack;
	class IMenuAchievements;
	class IMenuAssets;
	class IMenuDeviceFiles;
	class IMenuDiscFolder;
	class IMenuTyping;
	class IMenuUpdates;
	class FVram;
	class IVramUploads;
	struct FPlayClock;

	/** The Menu program's modes, as the field and the world map ask for them. */
	enum class EMenuMode : uint8
	{
		Normal = 0,
		MemberChange = 1,
		/** The title screen: Sound, Continue, New Game. */
		LoadGame = 2,
		EnterName = 3,
		Shop = 4,
		GearShop = 5,
		DiscChange = 6,
		/** The port's own, which no script asks for: the clear file's save on the ending's last picture (ClearFile.h). */
		ClearFile = 0x10,
	};

	/** What the game asks of the menu. */
	struct FMenuRequest
	{
		EMenuMode Mode = EMenuMode::Normal;
		/** The mode's parameter: in the Normal Menu, whether saving is allowed (a save point's, or the world map's). */
		uint8 Param = 0;
		/** The gears can be neither boarded nor left where the menu was opened. */
		bool bGearBoardingLocked = true;
		/** Member Change opened from free play: keeps the party's size and required gear access, and trades only whom PartyChange allows. */
		bool bKeepParty = false;
		bool bRequiresGears = false;
	};

	/** The sound the menu makes: the system effects of the field's resident effect file, and the sound's output. */
	class IMenuSound
	{
	public:
		virtual ~IMenuSound() = default;

		/** One of the menus' system effects (1 the cursor, 2 a confirm, 3 a cancel, 4 the buzzer...). */
		virtual void PlaySystemEffect(uint8 Effect) = 0;
		/** Play on an available effect pair so simultaneous sounds keep their own voices. */
		virtual void PlayEffect(uint8 Effect) = 0;
		/** The sound stands still while no controller is connected, and goes on. */
		virtual void Pause() = 0;
		virtual void Resume() = 0;

		/** The sound driver's output: 0 mono, 1 stereo, 2 stereo with one side inverted ("wide"). */
		virtual int32 OutputMode() const = 0;
		virtual void SetOutputMode(int32 Mode) = 0;
	};

	/** A Disc 2 expansion of the Mods folder, as the Modding page shows it. */
	struct FMenuExpansion
	{
		/** Its mod's folder, by which the player's choice names it. */
		std::string Folder;
		FModInfo Info;
		/** False for one whose documents cannot be played; the log says why. */
		bool bPlayable = false;
		/** Set for one that is Export Disc 2's export as it was written, which changes nothing until edited. */
		bool bUnchanged = false;
		/** How many of its documents are written for another disc than the player's, once tried on it; the log names them. */
		int32 ForAnotherDisc = 0;
	};

	/** What copying the example scenes into the Mods folder came to. */
	enum class EExampleScenesCopy : uint8
	{
		Copied,
		/** A copy is in the Mods folder already, which only a copy that replaces it goes over. */
		AlreadyThere,
		Failed,
	};

	/** The mods the game found in its Mods folder, as the options screen offers them. */
	struct FMenuMods
	{
		/** Perfect Works Build was found, and its version (empty where its README names none). */
		bool bPerfectWorks = false;
		std::string PerfectWorksVersion;
		/** What the game took from it as it started; the settings' choice applies from the next start. */
		FPerfectWorksOptions PerfectWorksInUse;
		/** SadNES cITy's Italian translation's patch was found, and what the game took from it as it started. */
		bool bItalian = false;
		FItalianOptions ItalianInUse{};
		/** The Disc 2 expansions of the Mods folder as the game started (StoryLibrary.h), in their folders' order. */
		std::vector<FMenuExpansion> Expansions{};
	};

	/**
	 * The player's settings, which the options screen shows and changes: a change takes effect at once,
	 * and the settings are kept (written for the next session) as the screen closes.
	 */
	class IMenuSettings
	{
	public:
		virtual ~IMenuSettings() = default;

		virtual const FPlayerSettings& Settings() const = 0;
		virtual void Change(const FPlayerSettings& Settings) = 0;
		virtual void Keep() = 0;
		/** What the display offers the Display page; none where the game has no window. */
		virtual FDisplayModes DisplayModes() const { return {}; }
		virtual IMenuAssets* Assets() const { return nullptr; }
		/** The device's file picker, which the Saves page's transfers go through; none where the game browses the computer's folders itself. */
		virtual IMenuDeviceFiles* DeviceFiles() const { return nullptr; }
		/** The computer's folder dialog for the disc folder, on the Saves page; none where the game has no such page row. */
		virtual IMenuDiscFolder* DiscFolder() const { return nullptr; }
		/** Whether a newer version is out, on the Display page; none where the game cannot ask. */
		virtual IMenuUpdates* Updates() const { return nullptr; }
		/** The game's achievements at RetroAchievements, on a page of their own; none where the game cannot ask for them. */
		virtual IMenuAchievements* Achievements() const { return nullptr; }
		/** The mods found; none where the game looked for none. */
		virtual FMenuMods Mods() const { return {}; }
		/** Whether the game has its example scenes to copy into the Mods folder. */
		virtual bool HasExampleScenes() const { return false; }
		/** Copies them into the Mods folder as an expansion (ExamplesFolder), replacing a copy there only with bReplace. */
		virtual EExampleScenesCopy CopyExampleScenes(bool) { return EExampleScenesCopy::Failed; }
		/** The voices and movie subtitles the game was given, which the Sound page offers; none where it says nothing of them. */
		virtual FSoundSources SoundSources() const { return {}; }
	};

	/** A key, button or axis the player pressed, by the engine's name for it. */
	struct FPressedKey
	{
		std::string Key;
		/** For an axis moved, the way it moved: +1 for a stick or the mouse moved up or right and the wheel turned up, -1 for the other way; 0 for a key or button pressed. */
		int32 Axis = 0;

		bool operator==(const FPressedKey&) const = default;
	};

	/**
	 * The player's keys as the host's input has them, for the options screen's Controls page to bind: while it
	 * listens, every key, button, stick and mouse movement pressed in order, before (and instead of) the game's
	 * buttons; and the devices the player uses.
	 */
	class IMenuKeys
	{
	public:
		virtual ~IMenuKeys() = default;

		/** Starts or stops listening. While it listens the game is given no buttons, and none after it stops until every one is let go. */
		virtual void Listen(bool bListening, bool bControllerChords = false) = 0;
		/** The next key pressed since listening began, oldest first; none when there are no more. */
		virtual std::optional<FPressedKey> TakePressed() = 0;

		/** The devices the player last pressed something on. */
		virtual EInputFamily LastFamily() const = 0;
		/** The icons of the gamepad the player uses, or last used (Xbox's before any). */
		virtual EButtonIconSet GamepadIcons() const = 0;
	};

	/**
	 * What the menu takes from the game around it: the disc's files (for a new game's state), what the
	 * menu reads of them, the game's state, random numbers, the console's pad and play clock, the sound,
	 * the text system's font, name tables and button map, and the disc played from. Each must outlive
	 * the menu.
	 */
	/** The game's discs as the menu asks for them. */
	class IMenuDiscs
	{
	public:
		virtual ~IMenuDiscs() = default;
		/** Whether the game can read disc Disc (0 the first), looking for it again where it has not been found. */
		virtual bool HasDisc(int32 Disc) = 0;
	};

	struct FMenuServices
	{
		const FCdImage* Image = nullptr;
		const FGameFileIndex* Index = nullptr;
		const FMenuResources* Resources = nullptr;
		FGameState* Game = nullptr;
		FPsxRandom* Random = nullptr;
		FKernelPad* Pad = nullptr;
		FPlayClock* Clock = nullptr;
		/** None: nothing is heard. */
		IMenuSound* Sound = nullptr;
		FMesContext Text;
		/** The disc in the drive, 1 or 2. */
		int32 Disc = 1;
		/** The kernel's globals a new game resets beside the state (the chained battle) and the disc the game asks for; none on the menu's own. */
		FKernelState* Kernel = nullptr;
		/** The player's saves, which the File screen shows two stores at a time; none: the File screen cannot open. */
		FSaveStore* Saves = nullptr;
		FMenuOptions Options;
		/** The fixes of the File screen's load. */
		FSaveLoadOptions LoadOptions;
		/**
		 * The player's settings: the title's Sound becomes the options screen, which the Normal Menu also
		 * opens from an orb of its own. None: the original's menus.
		 */
		IMenuSettings* Settings = nullptr;
		/** The player's keys, which the options screen's Controls page rebinds; none: the screen has no Controls page. */
		IMenuKeys* Keys = nullptr;
		/** Text the player types, for the achievements' page to sign in with; none (or no keys): the screen has no such page. */
		IMenuTyping* Typing = nullptr;
		/** The game's discs: the disc prompts ask until the disc is there; none: they take any confirmation. */
		IMenuDiscs* Discs = nullptr;
		/** Closes the game: the title's arc has an Exit orb at its foot, under the other three; none: the original's arc. */
		std::function<void()> Quit;
		/**
		 * The Normal Menu's File screen loads too, and a game loaded there ends the menu with ProgramResult 2 for the
		 * program it runs in to go on from the save's map. Off: the original's File screen, which loads at the title alone.
		 */
		bool bLoadsInPlay = false;
		/** Told as a game loaded in play takes the place of the one played. */
		std::function<void()> LoadedInPlay;
		/**
		 * The party is shown in the order its player keeps it (FPartyOrder), which Right from the Normal Menu's arc
		 * arranges on the party's panels. Off: the original's menus, the party in the game's order, Right doing nothing.
		 */
		bool bArrangesParty = false;
		/**
		 * The port has the expanded second disc: a game that goes on to the second disc with no story mode chosen (at
		 * the disc change, or loaded from a save made before the choice) is asked which it plays, after the disc's
		 * prompt. Off: no game is asked, and each plays the original's.
		 */
		bool bStoryExpansion = false;
		/**
		 * The expansion the second disc's question offers now (the Modding page may change it while the question is
		 * asked), which a game answered Extended plays: its mod's folder (ExpansionMods.h), empty for the port's own, and
		 * its mod.txt's words. None: there is none to offer.
		 */
		std::function<std::optional<FMenuExpansion>()> OfferedExpansion;
		/**
		 * Whether a save of the expanded second disc that plays the expansion of a mod folder can be played so: one
		 * that cannot loads as the original second disc's game at its point. None: every such save can.
		 */
		std::function<bool(std::string_view)> PlaysExpansion;
		/** A line told to the player over the game, and for the log why: a save loaded otherwise than it was made. None: nothing is told. */
		std::function<void(std::string Line, std::string Why)> Tell;
		/**
		 * Where a game of the expanded second disc goes on in the original's: a save made where the original stands
		 * elsewhere is the original's at that point, keeping the game's own place for the port. None: every save is
		 * the game's state as it is.
		 */
		const FStoryWayBack* WayBack = nullptr;
	};

	/**
	 * The Menu program, run frame by frame: each frame is one vertical blank of the console, the menu's
	 * code running until its frame is drawn and the blank passing with the controller's buttons. What it
	 * leaves the game (a new game, a changed state, the mode's result) is in the game state once it has ended.
	 */
	class FMenuProgram
	{
	public:
		WELTALLCORE_API FMenuProgram(const FMenuServices& Services, const FMenuRequest& Request);
		WELTALLCORE_API ~FMenuProgram();
		FMenuProgram(const FMenuProgram&) = delete;
		FMenuProgram& operator=(const FMenuProgram&) = delete;

		/**
		 * The menu's next frame, then the vertical blank after it with Held down (the play time, the
		 * pad and the play clock take it). False, with no frame drawn, once the menu has ended; an error
		 * names what the port does not run yet, and the menu stays where it stopped. Uploads, when given,
		 * sees each image the menu loads into its VRAM meanwhile, in order.
		 */
		[[nodiscard]] WELTALLCORE_API TResult<bool> Frame(FPadState Held, IVramUploads* Uploads = nullptr);

		/**
		 * The menu's code up to its next frame drawn, without the vertical blank after it: for a caller
		 * that runs the console's vertical blanks itself (the game's loop, before each frame). False once
		 * the menu has ended; errors as Frame's.
		 */
		[[nodiscard]] WELTALLCORE_API TResult<bool> Step(IVramUploads* Uploads = nullptr);

		bool HasEnded() const { return bEnded; }

		/** L1, R1, Start and Select were held where the menu allows the console's soft reset: it has ended so. */
		WELTALLCORE_API bool EndedBySoftReset() const;

		/** What the last frame drew, and VRAM as it left it. */
		WELTALLCORE_API const FMenuFrame& Snapshot() const;
		WELTALLCORE_API const FVram& Vram() const;

		/** The gear shop's model (its gear drawn under the frame's Gear view); none in the other modes. */
		WELTALLCORE_API const FGearShopModel* GearModel() const;

		/** The menus' files and tables the program draws with (its sprite sheet, for the player's button icons). */
		WELTALLCORE_API const FMenuResources& Resources() const;

	private:
		FMenuServices Services;
		/** The module the mode runs. */
		std::unique_ptr<FMenuModule> Module;
		/** The module's run, from its first frame. */
		TMenuTask<> Root;
		bool bEnded = false;
	};
}
