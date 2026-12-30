#pragma once

#include "Foundation/Report.h"
#include "Foundation/Result.h"
#include "Game/PlayerSettings.h"
#include "Input/ControlBindings.h"
#include "Input/PadLatch.h"
#include "Input/PadState.h"
#include "Media/DiscIdentification.h"
#include "Media/DiscLanguage.h"
#include "Timing/TickClock.h"

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Weltall
{
	class FAchievementBanner;
	class FAchievements;
	class FDeathblowListScreen;
	class FExpansionTrials;
	class FGameFileIndex;
	class FGameLoop;
	class FGameSession;
	class FGameSoundSession;
	class FIso9660;
	class FMenuGameMenus;
	class FMessageLog;
	class FMessageLogScreen;
	class FPerfectWorksSubtitles;
	class FPsxExecutable;
	class FSaveStateSlots;
	class FSaveStore;
	class FStateNotice;
	class FStoryLibrary;
	class FStoryPacks;
	class IButtonGlyphs;
	class IGameDiscDrive;
	class IMenuDeviceFiles;
	enum class EExampleScenesCopy : uint8;
	struct FFieldViewInput;
	struct FGamePads;
	struct FSaveState;
	struct FSaveStateTold;

	/** What draws a game run: told of every frame of the game, so that it has what the display shows between the last two. */
	class IGameRunView
	{
	public:
		virtual ~IGameRunView() = default;

		/** The console started, or started again: nothing the one before drew is shown any more. */
		virtual void StartConsole() = 0;

		/** The game ran a frame, the first of its program where bNewProgram says so; the run's programs are as it left them. */
		virtual void Follow(bool bNewProgram) = 0;
	};

	/** What a game runs with, from before its power-on; what is pointed to must outlive the run. */
	struct FGameRunSetup
	{
		const FIso9660* Disc = nullptr;
		/** The game's other disc, whose movies play once the game asks for it; none where the player does not have it. */
		const FIso9660* OtherDisc = nullptr;
		FPlayerSettings Settings;
		/** Starts the game's sound afresh, as the console's start-up does, and returns it; null when it cannot. It must outlive the next call. */
		std::function<FGameSoundSession*()> StartSound;
		/** Reads the port's own story documents. */
		std::function<TResult<FStoryPacks>()> ReadStory;
		/** The player's folder of mods, whose Disc 2 expansions are read beside the port's story. */
		std::filesystem::path ModsFolder;
		/** Copies the game's example scenes into ModsFolder, over a copy there with its argument; none where the game has none. */
		std::function<EExampleScenesCopy(bool)> CopyExampleScenes;
		/** Whether the game stops at a case no script reaches; the player's builds carry play past it. */
		bool bStopsAtUnreached = true;
		FReportLine Report;
	};

	/**
	 * The game as its kernel runs it: the publisher's notice, the opening movie, the field and the programs after it as
	 * the loop hands one to the next, run at the NTSC console's vertical blanks with the controller latched at each. What
	 * the port does not run yet stops the game, reported, the last frame staying. The pad's soft reset starts it again
	 * from power-on, its sound too; a save state goes on in a console started again. A battle fought at the player's
	 * battle speed has its vertical blanks come that many times as fast (GamePace); the sound and the play time keep their
	 * own pace. The save states' keys, the lines told over the game and the message log, which holds it still, are here too.
	 */
	class FGameRun
	{
	public:
		/** Changes a new game before the field map is entered with it. */
		using FStateStaged = std::function<void(FGameSession&)>;
		/** Told of the player's framing of the field and the world map whenever the player's view moves it. */
		using FCameraMoved = std::function<void(const FFieldCameraOffsets&, const FWorldMapCameraOffsets&)>;
		/** Told of the battle speed whenever the player steps it in a battle. */
		using FBattleSpeedStepped = std::function<void(EBattleSpeed)>;
		/** Told once why the game stopped: at something the port does not run yet, or as a restarted console could not start. */
		using FStopped = std::function<void(const FError&)>;
		/** Looks again where the player keeps the discs for the disc of a release; null while it is still not there. */
		using FDiscSought = std::function<const FIso9660*(EDiscRelease)>;

		/** A game not yet started, which View draws; it must outlive the run. */
		WELTALLCORE_API FGameRun(FGameRunSetup InSetup, IGameRunView& InView);
		WELTALLCORE_API ~FGameRun();
		FGameRun(const FGameRun&) = delete;
		FGameRun& operator=(const FGameRun&) = delete;

		/** The console powered on; the reason when it cannot start. The run is used only once it, or EnterField, has started it. */
		[[nodiscard]] WELTALLCORE_API std::optional<FError> PowerOn();

		/** A new game entering field map Number at once (bits 14 and 15: in gears), the game as Staged leaves it; the reason when it cannot start. */
		[[nodiscard]] WELTALLCORE_API std::optional<FError> EnterField(uint16 Number, FStateStaged Staged = nullptr);

		/** Lets one display frame's real time pass with the controller buttons the player holds. */
		WELTALLCORE_API void Update(double DeltaSeconds, FPadState Held);

		/** The controllers, before each Update. */
		WELTALLCORE_API void SetPads(const FGamePads& Pads);

		/** What the player did to the view in the display frame, before its Update; the wheel scrolls the message log while it is open. */
		WELTALLCORE_API void AddViewInput(const FFieldViewInput& Input);

		/**
		 * One of the port's own keys pressed: the game saved to the chosen slot where the moment allows it, loaded from it
		 * anywhere, or the slot stepped, each told over the game; the message log or the Deathblow list opened over the
		 * game, or closed; or the speed stepped where the game can go faster. While either is open the others' keys do nothing.
		 */
		WELTALLCORE_API void PressPortKey(EControlAction Action);

		/** The player changed the settings: the game follows them from the next frame. */
		WELTALLCORE_API void ApplySettings(const FPlayerSettings& InSettings);

		/** The settings as the game has them now: the player's framing of the field moves with the view. */
		WELTALLCORE_API const FPlayerSettings& Settings() const;

		/** Where the game's programs learn how the PlayStation buttons are shown; it must outlive the run. */
		WELTALLCORE_API void SetButtonGlyphs(const IButtonGlyphs* InGlyphs);
		const IButtonGlyphs* ButtonGlyphs() const { return Glyphs; }

		/** The player's saves, which the Menu's File screen shows; it must outlive the run. */
		WELTALLCORE_API void SetSaves(FSaveStore* InSaves);

		/** The player's save state slots, which the states' keys save to and load from; it must outlive the run. None: the keys do nothing. */
		void SetSaveStates(FSaveStateSlots* InStates) { StateSlots = InStates; }

		/**
		 * The game's achievements at RetroAchievements, given before the console starts: told of the discs, of every frame and
		 * of the save states, their unlocks shown over the game and heard as the settings have it. It must outlive the run.
		 */
		void SetAchievements(FAchievements* InAchievements) { Achievements = InAchievements; }

		/** The device's file picker, for the options screen's Saves page; a disc it adds during play gives its voices at once. It must outlive the run. */
		WELTALLCORE_API void SetDeviceFiles(IMenuDeviceFiles* InFiles);

		/**
		 * Perfect Works Build's movie subtitles, which every session of the run is given (null: none); bInUse: the game
		 * plays with the mod. They must outlive the run.
		 */
		WELTALLCORE_API void SetPerfectWorksSubtitles(std::array<const FPerfectWorksSubtitles*, 2> Subtitles, bool bInUse);

		/** The languages the player's discs give, between which the Sound page offers a choice, and the one the game is in. */
		WELTALLCORE_API void SetLanguages(FGameLanguages InLanguages);

		/**
		 * Where a disc is looked for when the game asks for it and was not given it at power-on (the player may put it there
		 * while the game asks); the disc found must outlive the run. None: it is never found.
		 */
		WELTALLCORE_API void SetDiscSought(FDiscSought InDiscSought);

		void SetCameraMoved(FCameraMoved InCameraMoved) { CameraMoved = std::move(InCameraMoved); }
		void SetBattleSpeedStepped(FBattleSpeedStepped InBattleSpeedStepped) { BattleSpeedStepped = std::move(InBattleSpeedStepped); }
		void SetStopped(FStopped InStopped) { Stopped = std::move(InStopped); }

		/** Whether the game has stopped at something the port does not run yet. */
		WELTALLCORE_API bool HasStopped() const;

		/** While the message log or the Deathblow list is open, nothing of the game runs: it takes the buttons, and the game makes no sound. */
		bool HoldsGame() const { return LogScreen != nullptr || DeathblowScreen != nullptr; }

		/** Whether the game reads its second controller now: only then does a second player's gamepad fill the second port. */
		WELTALLCORE_API bool ReadsSecondPad() const;

		/** Whether the game runs each port's motor now. */
		WELTALLCORE_API std::array<bool, 2> Motors() const;

		/** Whether L1 and R1 step the exploration's speed now, so the view leaves them alone. */
		WELTALLCORE_API bool UsesShouldersForSpeed() const;

		/** How far the display lies from the game's last frame but one to its last: 1 is the last. */
		WELTALLCORE_API float FrameAlpha() const;

		/** The programs the game runs; null where the console could not start again. */
		FGameLoop* Loop() { return GameLoop.get(); }
		const FGameLoop* Loop() const { return GameLoop.get(); }
		FGameSession* Session() { return Console.get(); }
		const FGameSession* Session() const { return Console.get(); }

		/** The Menu every session of the run is given, which takes the host's services for the options screen and the title. */
		FMenuGameMenus& Menus() { return *GameMenus; }
		const FMenuGameMenus& Menus() const { return *GameMenus; }

		const FDiscIdentity& Identity() const { return DiscIdentity; }

		/** The line told over the game. */
		FStateNotice& Notice() const { return *StateNotice; }

		/** The achievements unlocked, as they are shown over the game. */
		FAchievementBanner& UnlockBanner() const { return *AchievementBanner; }

		/** A line for the log, as the setup's Report has it. */
		WELTALLCORE_API void Report(EReport Kind, const std::string& Line) const;

		/** The message log's screen while it is open over the game, null otherwise. */
		FMessageLogScreen* OpenMessageLog() const { return LogScreen.get(); }

		/** The Deathblow list's screen while it is open over a battle, null otherwise. */
		const FDeathblowListScreen* OpenDeathblowList() const { return DeathblowScreen.get(); }

	private:
		friend class FGameRunDrive;

		struct FVoiceSource
		{
			EDiscRelease Release;
			const FIso9660* Disc;
			std::unique_ptr<FGameFileIndex> Index;
		};

		/** What the run reads once, before its first console: the disc's program and file index, the port's story. */
		std::optional<FError> ReadFiles();
		/** The console's start: from power-on, entering a field map, or going on from a save state; the reason when it cannot. */
		std::optional<FError> Start(std::optional<uint16> FieldMap, const FSaveState* State = nullptr);
		void RunFrame();
		/** The game stopped: reported, and the host told. */
		void Stop(const FError& Error);
		/** Whoever keeps the settings is told what the game changed in them by itself: the player's framing, the battle speed. */
		void KeepPlayedSettings();
		/** The chosen slot's state loaded in a console started again; where it cannot be, the console powered on afresh. */
		void LoadState();
		/** A line shown over the game, and why it was told reported. */
		void Tell(const FSaveStateTold& Told);
		/** The message log opened over a running game at its newest message, or closed if it is open. */
		void ToggleMessageLog();
		/** The Deathblow list opened over a battle being fought, or closed if it is open. */
		void ToggleDeathblowList();
		/** The speed of the battle fought, or of the field or the world map, a step faster or slower. */
		void StepSpeed(bool bFaster);
		/** The open screen of the port's own given a display frame, and closed once the player has closed it; false with none open. */
		bool UpdateHeldScreen(double DeltaSeconds, FPadState Held);

		/** The achievements follow a frame just run, the first controller as HeldPerVblank has it. */
		void FollowAchievements();
		/** The achievements' answers and what was unlocked, whether the game runs or not. */
		void UpdateAchievements(double DeltaSeconds);

		/** A console just started takes the other disc and the drive that looks for one it was not given. */
		void GiveDiscs();
		/** The other disc's program and file index read; the reason where they cannot be. */
		std::optional<FError> ReadOtherDisc();
		/** The session asks for disc Number, which it was not given: the other disc looked for, and given it when found. */
		void SeekDisc(int32 Number);
		/** The library's Disc 2 expansions tried on the disc the session reads its files from, unless they were tried on it already. */
		void TryExpansions();
		void RefreshVoiceDiscs();
		/** Discs the player added through the device's picker during play give their voices and subtitles at once. */
		void FollowAddedDiscs();

		FGameRunSetup Setup;
		IGameRunView& View;
		std::unique_ptr<FPsxExecutable> Executable;
		std::unique_ptr<FGameFileIndex> Index;
		std::unique_ptr<FGameFileIndex> OtherIndex;
		std::vector<FVoiceSource> VoiceSources;
		FDiscIdentity DiscIdentity{EDiscRelease::UsaDisc1, 1, ""};
		/** The session's drive, which asks DiscSought. */
		std::unique_ptr<IGameDiscDrive> Drive;
		const IButtonGlyphs* Glyphs = nullptr;
		FSaveStore* Saves = nullptr;
		FSaveStateSlots* StateSlots = nullptr;
		IMenuDeviceFiles* DeviceFiles = nullptr;
		/** The picker's status the run last followed. */
		uint64 DeviceFilesRevision = 0;
		std::array<const FPerfectWorksSubtitles*, 2> PerfectWorksSubtitles{};
		bool bPerfectWorksInUse = false;
		FGameLanguages Languages;
		FDiscSought DiscSought;
		FCameraMoved CameraMoved;
		FBattleSpeedStepped BattleSpeedStepped;
		FStopped Stopped;
		FStateStaged StateStaged;

		std::unique_ptr<FMenuGameMenus> GameMenus;
		/** The port's own documents and the Disc 2 expansions of the Mods folder: the library every session takes its games' story from. */
		std::unique_ptr<FStoryLibrary> Story;
		/** What the expansions of Story come to on the session's disc; it reads Story, so it goes first. */
		std::unique_ptr<FExpansionTrials> ExpansionTrials;
		/** What the game's dialogue windows typed, kept through the consoles started again. */
		std::unique_ptr<FMessageLog> MessageLog;
		std::unique_ptr<FGameSession> Console;
		std::unique_ptr<FGameLoop> GameLoop;

		FTickClock Vblanks;
		FPadLatch Latch;
		FPadLatch SecondLatch;
		/** Each controller at each vertical blank since the last frame. */
		std::vector<FPadState> HeldPerVblank;
		std::vector<FPadState> SecondHeldPerVblank;
		/** The loop's count of programs run at its last frame. */
		int32 ProgramRuns = -1;

		std::unique_ptr<FStateNotice> StateNotice;
		FAchievements* Achievements = nullptr;
		/** The disc whose achievements are followed: 0 or 1, -1 before the first. */
		int32 AchievementsDisc = -1;
		std::unique_ptr<FAchievementBanner> AchievementBanner;
		std::unique_ptr<FMessageLogScreen> LogScreen;
		/** It reads the running battle's sheet and text: closed before the program or the console goes. */
		std::unique_ptr<FDeathblowListScreen> DeathblowScreen;
		/** The buttons last held, and those held as the log or the list closed: the game is not given them until they are let go. */
		uint16 LastHeld = 0;
		uint16 HeldThroughScreen = 0;
		/** The wheel's notches not yet scrolled. */
		float LogWheel = 0.0f;
	};
}
