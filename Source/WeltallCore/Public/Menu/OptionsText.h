#pragma once

#include "Menu/MenuLanguage.h"

#include <array>
#include <string_view>

/**
 * Every word the options screen shows, in one place: the pages' titles, each row's label, its values and its help, and
 * what the pages say back after an action; and the port's other words in the game's menus and on its own screens.
 *
 * They are written here in English, and in the other languages in Private/Menu/Languages, by their English: a text
 * changed here is changed there too (the tests name the ones left behind).
 *
 * The rules a text must keep, in every language (the tests check them against the game's font):
 * - a help breaks into lines by itself, three at most of about 30 letters, and a row's label and value share one line;
 * - the font has letters, digits, spaces and + , - . / ! " # % & ' ( ) : ? [ ] = only (no semicolon), the accented
 *   letters of FMesFont, and in Japanese the characters of the Japanese release;
 * - "{}" is filled in as the game runs, in order: a count, a card's name, a file's...
 * Lists of values are in the order the setting steps through them.
 */
namespace Weltall::OptionsText
{
	/** A row's label and its help. */
	struct FRow
	{
		FWords Label;
		FHelp Help;
	};

	/** A question the port asks in the Menu's window: its line, its two answers, and the help on each. */
	struct FOffer
	{
		FWords Question;
		FWords Left;
		FWords Right;
		FHelp LeftHelp;
		FHelp RightHelp;
	};

	inline constexpr FWords On = "On";
	inline constexpr FWords Off = "Off";

	namespace Titles
	{
		inline constexpr FWords Options = "Options";
		inline constexpr FWords Display = "Display";
		inline constexpr FWords Sound = "Sound & Language";
		inline constexpr FWords Camera = "Camera";
		inline constexpr FWords Fixes = "Fixes";
		inline constexpr FWords CustomFixes = "Custom Fixes";
		inline constexpr FWords Crt = "CRT Filter";
		inline constexpr FWords Controls = "Controls";
		inline constexpr FWords Saves = "Saves";
		inline constexpr FWords Import = "Import";
		inline constexpr FWords RetroAchievements = "RetroAchievements";
		inline constexpr FWords Achievements = "Achievements";
		inline constexpr FWords Assets = "Assets";
		inline constexpr FWords Modding = "Modding";
		inline constexpr FWords PerfectWorks = "Perfect Works";
		inline constexpr FWords Italian = "Italian";
	}

	namespace Display
	{
		inline constexpr FRow FullScreen{"Fullscreen", "Runs in borderless fullscreen. Turn this off to play in a window."};
		inline constexpr FRow Resolution{"Resolution", "The size of the game window. Fullscreen ignores it."};
		/** Where the game always fills the screen, as on a phone. */
		inline constexpr FRow PictureResolution{"Resolution", "Higher is sharper. Lower can run smoother and use less battery."};
		/** The value: width, then height. */
		inline constexpr std::string_view ResolutionValue = "{} x {}";
		inline constexpr FRow FrameRate{"Frame rate", "Lower uses less battery and keeps your device cooler."};
		inline constexpr std::string_view FrameRateValue = "{} fps";
		/** On keeps the mouse in the window. */
		inline constexpr FRow WindowMouse{"Lock mouse to window", "Keeps the mouse in the window. When off, hold a mouse button to turn the camera."};
		inline constexpr std::array<FWords, 2> WindowMouseValues{On, Off};
		inline constexpr FRow Aspect{"Aspect ratio", "Auto matches the shape of your window or screen."};
		inline constexpr std::array<FWords, 3> AspectValues{"Auto", "16:9", "4:3"};
		inline constexpr FRow IntegerScaling{"Integer scaling", "Scales by whole numbers for even pixels and scanlines. May add black borders."};
		inline constexpr FRow Sorting{"Depth sorting", "Fixes characters and Gears showing through things. All also fixes the scenery."};
		inline constexpr std::array<FWords, 3> SortingValues{"Original", "Characters", "All"};
		inline constexpr FRow SceneryFilter{"Scenery filter", "Crisp steadies pixels in motion. Smooth blurs them. Upscaled redraws them."};
		inline constexpr FRow SpriteFilter{"Sprite filter", "Crisp steadies pixels in motion. Smooth blurs them. Upscaled redraws them."};
		inline constexpr std::array<FWords, 4> FilterValues{"Sharp", "Crisp", "Smooth", "Upscaled"};
		inline constexpr FRow MovieFilter{"Movie filter", "Upscaled makes movies cleaner and sharper. Smooth is the original look."};
		inline constexpr std::array<FWords, 2> MovieFilterValues{"Smooth", "Upscaled"};
		inline constexpr FRow Crt{"CRT filter", "Makes the game look like it's on a CRT. Press Confirm to adjust the effect."};
		inline constexpr std::array<FWords, 4> CrtValues{"Off", "Monitor", "TV", "Custom"};
		inline constexpr FRow AntiAliasing{"Anti-aliasing", "Smooths jagged edges. Supersampling looks better than MSAA, but is slower."};
		inline constexpr std::array<FWords, 3> AntiAliasingValues{"Off", "MSAA", "Supersampling"};
		inline constexpr FRow Culling{"Widescreen scenery", "Full draws scenery across the whole screen. Original can leave gaps at the sides."};
		inline constexpr std::array<FWords, 2> CullingValues{"Original", "Full"};
		inline constexpr FRow Pilots{"Pilot sprites", "Detailed uses the party's normal sprites on foot in areas built for Gears."};
		/** The values with the party's own sprites on, then off. */
		inline constexpr std::array<FWords, 2> PilotsValues{"Detailed", "Original"};
		inline constexpr FRow Gears{"Gears on the field", "Shows Gears as their 3D battle models, everywhere or everywhere but in cutscenes."};
		inline constexpr std::array<FWords, 3> GearsValues{"Sprites", "3D in play", "Always 3D"};
		inline constexpr FRow ChapterCards{"Chapter titles", "Shows a title at the start of each chapter."};
		inline constexpr FRow TextSpeed{"Text speed", "How fast dialogue appears."};
		inline constexpr std::array<FWords, 4> TextSpeedValues{"Normal", "2x", "4x", "Instant"};
		inline constexpr FRow AutoAdvance{"Auto-advance text", "Moves dialogue along without a button press. Choices still wait for you."};
		inline constexpr std::array<FWords, 4> AutoAdvanceValues{"Off", "Slow", "Normal", "Fast"};
		inline constexpr FRow BattleSpeed{"Battle speed", "Change it in battle with Camera left and right. Story battles start at Normal."};
		inline constexpr std::array<FWords, 3> BattleSpeedValues{"Normal", "2x", "4x"};
		inline constexpr FRow BattleTextBoxes{"Battle text boxes", "Fit to text sizes the boxes in story battles to their messages."};
		inline constexpr std::array<FWords, 2> BattleTextBoxesValues{"Original", "Fit to text"};
		inline constexpr FRow BattleFlashes{"Battle flashes", "Reduced dims the bright flashes of attacks and Ethers. Off removes them."};
		inline constexpr std::array<FWords, 3> BattleFlashesValues{"Original", "Reduced", "Off"};
		inline constexpr FRow PauseInBackground{"Pause in background", "Pauses the game while you're in another window."};
		inline constexpr FRow WeightUnit{"Weight units", "The units for characters' weight on the Status screen."};
		inline constexpr std::array<FWords, 2> WeightUnitValues{"Pounds", "Kilograms"};
		inline constexpr FRow CardAnimation{"Save/load animation", "How long the memory card animation plays when you save or load."};
		inline constexpr std::array<FWords, 5> CardAnimationValues{"Off", "Original", "1 second", "2 seconds", "3 seconds"};
		inline constexpr FRow Compass{"Compass position", "How far out the compass sits: at the edge of a 4:3, 16:9 or 21:9 image, or of the screen."};
		inline constexpr std::array<FWords, 5> CompassValues{"4:3", "16:9", "21:9", "Screen", "Off"};
		inline constexpr FRow GraphicsApi{"Graphics API", "Try DirectX 11 if the screen stays black or the game freezes. Restart to apply."};
		inline constexpr std::array<FWords, 2> GraphicsApiValues{"DirectX 12", "DirectX 11"};
	}

	/** Whether a newer version is out: the Display page's last rows, and the title's line under the version. */
	namespace Updates
	{
		inline constexpr FRow Check{"Check for updates", "Checks GitHub for a newer version of Weltall."};
		inline constexpr FWords Checking = "Checking...";
		inline constexpr FWords UpToDate = "Up to date";
		inline constexpr FWords Failed = "Failed";
		inline constexpr FHelp FailedHelp = "Couldn't connect to GitHub. Press Confirm to try again.";
		/** Check's row once a newer version is known, its number the value. */
		inline constexpr FRow Available{"Update available", "Press Confirm to open the download page:\ngithub.com/Roman215/Weltall"};
		inline constexpr FRow AtStart{"Check at startup", "Checks each time the game starts and tells you on the title screen."};
		inline constexpr FWords OnTitle = "Update available";
	}

	/** RetroAchievements' page: signing in, then the achievements and what an unlock does. */
	namespace Achievements
	{
		inline constexpr FRow Name{"Username", "Your username on\nretroachievements.org, where\naccounts are free."};
		inline constexpr FRow Password{"Password", "Weltall doesn't save your password. Press Enter when you're done."};
		inline constexpr FRow SignIn{"Sign in", "Unlock achievements on your RetroAchievements account as you play."};
		inline constexpr FWords SigningIn = "Signing in...";
		inline constexpr FWords Failed = "Failed";
		inline constexpr FHelp RefusedHelp = "Wrong username or password.";
		/** The sign-in kept from an earlier session no longer holds. */
		inline constexpr FHelp ExpiredHelp = "Your sign-in has expired. Enter your password again.";
		inline constexpr FHelp UnreachableHelp = "Couldn't connect to RetroAchievements. Press Confirm to try again.";
		/** The achievements' row: its value how many are unlocked, of how many. */
		inline constexpr FRow List{"Achievements", "Press Confirm to see the list. Unlocks count as casual (softcore)."};
		inline constexpr std::string_view Count = "{} / {}";
		inline constexpr FWords Loading = "Loading...";
		inline constexpr FWords Offline = "Offline";
		inline constexpr FHelp OfflineHelp = "Couldn't connect to RetroAchievements. Weltall keeps trying.";
		inline constexpr FWords NotSupported = "Not supported";
		inline constexpr FHelp NotSupportedHelp = "RetroAchievements doesn't support your version of the game.";
		inline constexpr FRow Messages{"Unlock messages", "Shows a message when you unlock an achievement."};
		inline constexpr FRow Sound{"Unlock sound", "Plays a sound when you unlock an achievement."};
		/** The help's "{}": whose account it is. */
		inline constexpr FRow SignOut{"Sign out", "You're signed in as\n{}."};
		inline constexpr FHelp SignOutAsked = "Press Confirm again to sign out.";
		/** The list's headings, with how many stand under each, and the word over their points. */
		inline constexpr FWords Locked = "Locked ({})";
		inline constexpr FWords Unlocked = "Unlocked ({})";
		inline constexpr FWords Points = "Points";
		/** How far the player is, "3/10". */
		inline constexpr FWords Progress = "Progress: {}";
		/** Over the game as one is unlocked: the line over its title and points. */
		inline constexpr FWords OnUnlock = "Achievement unlocked";
	}

	/** The CRT filter's parts. */
	namespace Crt
	{
		inline constexpr FRow Scanlines{"Scanlines", "How dark the lines across the picture are. 0 turns them off."};
		inline constexpr FRow Mask{"Phosphor mask", "The screen's color pattern: stripes like a monitor's, or slots like a TV's."};
		inline constexpr std::array<FWords, 3> MaskValues{{{"None", "No mask"}, "Stripes", "Slots"}};
		inline constexpr FRow MaskStrength{"Mask strength", "How visible the phosphor mask is."};
		inline constexpr FRow MaskSize{"Mask size", "The size of the mask's pattern. Coarse is easier to see."};
		inline constexpr std::array<FWords, 3> MaskSizeValues{"Fine", "Medium", "Coarse"};
		inline constexpr FRow Sharpness{"Sharpness", "How sharp the picture is. Lower is softer."};
		inline constexpr FRow ColorBleed{"Color bleed", "How far colors blur sideways, as they do over an old video cable. 0 turns it off."};
		inline constexpr FRow Glow{"Glow", "Adds a glow around bright areas."};
		inline constexpr FRow Curvature{"Curvature", "How curved the screen is. 0 is flat."};
		inline constexpr FRow Corners{"Rounded corners", "How round the screen's corners are."};
		inline constexpr FRow Vignette{"Vignette", "Darkens the corners of the picture."};
	}

	/** The Sound page: the volumes, the output, then the languages: the menus', the game's, its voices' and the movies' subtitles, as the discs and mods give them. */
	namespace Sound
	{
		inline constexpr FWords Volume = "Volume";
		inline constexpr FRow Master{"Master", "Overall volume."};
		inline constexpr FRow Music{"Music", "Music volume."};
		inline constexpr FRow Effects{"Effects", "Sound effects volume."};
		inline constexpr FRow VoiceVolume{"Voices", "Volume of the voices in battle."};
		inline constexpr FRow Movies{"Movies", "Volume of the movies, including their voices and music."};
		inline constexpr std::string_view VolumeValue = "{}%";
		inline constexpr FWords OutputHeading = "Output";
		inline constexpr FRow Output{"Sound mode", "Wide-Stereo spreads the sound wider. Mono plays the same sound on both sides."};
		inline constexpr std::array<FWords, 3> OutputValues{"Stereo", "Wide-Stereo", "Mono"};
		inline constexpr FRow InBackground{"Background audio", "Keeps the sound playing while you're in another window."};
		inline constexpr FWords Language = "Language";
		/** The port's own words'; its values are the languages' names in themselves (MenuLanguageNames) after this one. */
		inline constexpr FRow MenuLanguage{"Menu language", "The language of Weltall's own menus and messages. Auto matches the game's language."};
		inline constexpr FWords AutoLanguage = "Auto";
		/** The languages of the discs found, where they are of more than one; a disc's that is none of the menus' languages is Other. */
		inline constexpr FRow GameLanguage{"Game language", "Which of your discs to play. Restart to apply."};
		inline constexpr FHelp GameLanguageJapanese = "Which of your discs to play. The Japanese version has its own saves. Restart to apply.";
		inline constexpr FWords JapaneseDiscs = "Japanese";
		inline constexpr FWords RussianDiscs = "Russian";
		inline constexpr FWords OtherLanguage = "Other";
		inline constexpr FRow Voices{"Voices", "Auto matches your discs. Changes apply from the next movie or battle."};
		inline constexpr std::array<FWords, 3> VoiceValues{"Auto", {"English", "English voices"}, {"Japanese", "Japanese voices"}};
		/** The Voices row's help where the discs give one language. */
		inline constexpr FHelp OnlyEnglish = "For Japanese voices, put the undub discs in the Games folder.";
		inline constexpr FHelp OnlyJapanese = "For English voices, put the USA discs in the Games folder.";
		/** The same where discs are added through the device's file picker. */
		inline constexpr FHelp OnlyEnglishPicked = "For Japanese voices, add the undub discs on the Saves page.";
		inline constexpr FHelp OnlyJapanesePicked = "For English voices, add the USA discs on the Saves page.";
		/** The Voices row's help for the Japanese release. */
		inline constexpr FHelp JapaneseRelease = "The Japanese version only has Japanese voices.";
		inline constexpr FRow Subtitles{"Subtitles", "Subtitles in movies. Auto shows them only with Japanese voices."};
		inline constexpr std::array<FWords, 3> SubtitleValues{"Auto", "On", "Off"};
		/** The Subtitles row's help without the undub's discs, whose Japanese voices Auto waits for. */
		inline constexpr FHelp SubtitlesWithoutUndub = "Auto shows them only with Japanese voices, which need the undub discs.";
		inline constexpr FHelp DiscSubtitles = "Movie subtitles from the disc you're playing.";
		/** The Subtitles row where no disc or mod gives subtitles. */
		inline constexpr FWords NoSubtitles = "None found";
		inline constexpr FHelp NoSubtitlesHelp = "Needs the undub discs in the Games folder, or Perfect Works in the Mods folder.";
		inline constexpr FHelp NoSubtitlesPicked = "Needs the undub discs (Saves page) or Perfect Works (Modding page).";
		inline constexpr FRow SubtitleSource{"Subtitle source", "Whose subtitles to show. Auto uses Perfect Works when it's on."};
		inline constexpr std::array<FWords, 4> SubtitleSourceValues{"Auto", "Undub", "Perfect Works", "This disc"};
		/** The row's help without Perfect Works in Mods. */
		inline constexpr FHelp DiscSources = "Whose subtitles to show. Auto uses the ones made for the voices.";
		/** The Subtitle source row's help where one source gives subtitles. */
		inline constexpr FHelp OnlySource = "These are the only subtitles found.";
	}

	/** The Modding page: the game's balance as the player changes it, then the Assets page and the mods found. */
	namespace Modding
	{
		inline constexpr FRow PartyChanges{"Party changes", "Hold Gear L and press Menu on the field to change your party. Story limits apply."};
		inline constexpr FRow NewGamePlus{"New Game+ anytime", "Offers New Game+ without a clear save too. Nothing carries over then."};
		inline constexpr FWords Balance = "Balance";
		inline constexpr FRow Experience{"Experience", "How much experience battles give."};
		inline constexpr FRow Gold{"Gold", "How much gold battles give."};
		inline constexpr std::array<FWords, 9> RewardValues{"None", "1/4", "1/2", "3/4", "Normal", "1.5x", "2x", "3x", "4x"};
		inline constexpr FRow Encounters{"Encounters", "How often random battles happen on the field and the world map."};
		inline constexpr FRow DeathblowLevels{"Deathblow levels", "Turn this off to learn Deathblows at any level, by practice alone."};
		inline constexpr FRow DeathblowPractice{"Deathblow practice", "How fast you learn Deathblows. Instant teaches a new one after every battle."};
		inline constexpr std::array<FWords, 4> DeathblowPracticeValues{"Normal", "2x", "4x", "Instant"};
		inline constexpr FRow BattleRules{"Battle rules", "Rebalanced changes how battles, items and parts work, for mods that need it."};
		inline constexpr std::array<FWords, 2> BattleRulesValues{"Original", "Rebalanced"};
		inline constexpr FRow ArenaRules{"Arena rules", "Basic rebalances Battling. Expert also adjusts it for two players."};
		inline constexpr std::array<FWords, 3> ArenaRulesValues{"Original", "Basic", "Expert"};
		inline constexpr FRow DamageCap{"Damage cap", "Turn this off to let one hit do more than 9999 damage. Enemies can too."};
		inline constexpr FRow StoryMode{"Story mode", "Beat enemies in one hit, with no random battles. Battles you must lose don't change."};
		inline constexpr FRow ExplorationFastForward{"Field fast-forward", "Camera left and right, or keys set in Controls, change speed outside battle too."};
		inline constexpr FRow SystemId{"System ID", "Adds the transformations from HexBreaker's System ID mod. Spoils the story."};
		inline constexpr std::array<FWords, 5> EncounterValues{"None", "1/4", "1/2", "Normal", "2x"};
		inline constexpr FWords Mods = "Mods";
		inline constexpr FRow Assets{"Assets", "Export the game's files and use your own versions. Press Confirm to open."};
		/** "{}" is the version of the mod found; the other help where its release names none. */
		inline constexpr FRow PerfectWorks{"Perfect Works", "Perfect Works Build {} from the Mods folder. Press Confirm for options."};
		inline constexpr FHelp PerfectWorksUnversioned = "Perfect Works Build from the Mods folder. Press Confirm for options.";
		inline constexpr FRow Italian{"Italian", "SadNES cITy's translation from the Mods folder. Press Confirm for options."};
		/** The second disc's expansions in the Mods folder, and the game's example scenes copied there as one. */
		inline constexpr FWords Disc2 = "Disc 2";
		inline constexpr FRow Expansions{"Expansions", "Adds scenes from the Mods folder to Disc 2. Choose Extended when Disc 2 begins."};
		/** The expansion offered: "{}" its name, then who made it and its version (MadeBy, VersionNumber), as its mod.txt gives them. */
		inline constexpr FWords Expansion = "Expansion";
		inline constexpr FHelp ExpansionHelp = "{}\n{}\nLeft/Right: change expansion";
		inline constexpr FWords MadeBy = "by {}";
		inline constexpr FWords VersionNumber = "version {}";
		/** An expansion found that cannot be played, its name in the label's place. */
		inline constexpr FWords Unplayable = "Can't play";
		inline constexpr FHelp UnplayableHelp = "{}\ncan't be played. The log says why.";
		/** An expansion that plays with files written for another disc than the player's, its name in the label's place: then "1 file" or "N files". */
		inline constexpr FWords ForAnotherDisc = "Other disc";
		inline constexpr FHelp ForAnotherDiscHelp = "{}\nhas {} for a different disc. The log lists them.";
		/** An export of Disc 2 nobody has changed, which plays as the original until a file of it is edited. */
		inline constexpr FWords Unchanged = "Unchanged";
		inline constexpr FHelp UnchangedHelp = "{}\nis still the original Disc 2. Edit its files to play it.";
		/** Export Disc 2: its value is the export's progress (the Assets page's States, a percentage while working). */
		inline constexpr FRow ExportDisc2{"Export Disc 2", "Saves Disc 2's scripts and text as an expansion you can edit. Existing files are kept."};
		inline constexpr FHelp ExportDisc2Working = "Exporting Disc 2. Press Confirm to stop. Finished files are kept.";
		inline constexpr FHelp ExportDisc2Done = "Saved in Mods as \"Disc 2 (export)\". Edit a file, then restart to play it.";
		inline constexpr FHelp ExportDisc2Failed = "The export didn't finish. Check disk space and permissions, or see the log.";
		inline constexpr FHelp ExportDisc2Unavailable = "Needs the USA version's Disc 2 in the Games folder.";
		/** Make shareable, of the expansion offered: "{}" its name, then the copy's folder. Its value is the copy's progress, as Export Disc 2's. */
		inline constexpr FRow MakeShareable{"Make shareable", "{}\nMakes a copy with only your changes, to share with others."};
		inline constexpr FHelp MakeShareableWorking = "Copying your changes. Press Confirm to stop. Nothing is saved until it's done.";
		inline constexpr FHelp MakeShareableDone = "{}\nis in Mods, ready to share. Restart to try it.";
		inline constexpr FHelp MakeShareableFailed = "Couldn't make the copy. The log says which file and why.";
		inline constexpr FHelp MakeShareableUnavailable = "Needs the USA version's discs in the Games folder.";
		inline constexpr FHelp MakeShareableThere = "The copy already exists. Press Confirm again to replace it.";
		inline constexpr FRow ExampleScenes{"Extract example scenes", "Copies the example scenes to the Mods folder as a Disc 2 expansion."};
		inline constexpr FHelp ExampleScenesCopied = "Copied to the Mods folder. Restart, then choose Extended to play them.";
		inline constexpr FHelp ExampleScenesThere = "Already in the Mods folder. Press Confirm again to replace them and any changes.";
		inline constexpr FHelp ExampleScenesFailed = "Couldn't copy them to the Mods folder.";

		/**
		 * Where the game reaches the device's files only through its file picker (Android): External assets in the
		 * Assets page's place (its exports would make files nothing else reaches there), Perfect Works' row, then the
		 * device's rows under their heading: a mod or pack added, and each one on the device.
		 */
		inline constexpr FRow External{"External assets", "Uses the texture packs and files you've added below."};
		inline constexpr FHelp PerfectWorksPicked = "Perfect Works Build {}. Press Confirm for options.";
		inline constexpr FHelp PerfectWorksPickedUnversioned = "Perfect Works Build. Press Confirm for options.";
		inline constexpr FRow AddZip{"Add zip file", "Adds a mod or texture pack from a zip file."};
		inline constexpr FRow AddFolder{"Add folder", "Adds a mod or texture pack from a folder. Extract .7z and .rar files first."};
		/** A mod or pack on the device: its name, then its kind (EModItemKind's order) and size. */
		inline constexpr FHelp Item = "{}\n{}, {}.\nPress Confirm to remove it.";
		inline constexpr std::array<FWords, 5> ItemKinds{"Perfect Works Build", "Mod", "Texture pack", "Music pack", "Asset files"};
		inline constexpr FHelp RemoveAsked = "{}\nPress Confirm again to remove it from this device.";
		/** A pack whose zip stays where the player keeps it: its removal, and the zip no longer found. */
		inline constexpr FHelp LinkedRemoveAsked = "{}\nPress Confirm again to remove it. The zip file stays.";
		inline constexpr FWords Missing = "Missing";
		inline constexpr FHelp LinkMissing = "{}\nCouldn't find its zip file. Add it again.";
		/** Perfect Works, in the game's use: its value, and its help once removed or replaced by one added. */
		inline constexpr FWords OnRestart = "Pending";
		inline constexpr FHelp RemovedOnRestart = "{}\nwill be removed when you restart Weltall.";
		inline constexpr FHelp ReplacedOnRestart = "{}\nThe new version replaces it when you restart Weltall.";
		inline constexpr FHelp Removed = "Removed {}.";
		inline constexpr FHelp RemoveFailed = "Couldn't remove it.";
		/** A zip's progress, its files not counted before they are read: the file, then how much of the zip is read. */
		inline constexpr FHelp Extracting = "Extracting:\n{}\n{}% done";
		/** A folder's files listed before they are copied: the folder's name, then how many so far. */
		inline constexpr FHelp Scanning = "Scanning folder:\n{}\n{} files found";
		/** What a transfer added, Perfect Works switched on and External assets on for a pack: "{}" Perfect Works' version, a pack's name, a count of files. */
		inline constexpr FHelp PerfectWorksAdded = "Added Perfect Works{}. Restart Weltall to use it.";
		inline constexpr FHelp PerfectWorksNext = "Added Perfect Works{}. Restart to replace the current version.";
		inline constexpr FHelp TexturesAdded = "Added texture pack\n{}.";
		inline constexpr FHelp TexturesLinked = "Added texture pack\n{}.\nDon't move or delete the zip.";
		inline constexpr FHelp MusicAdded = "Added music pack\n{}.";
		inline constexpr FHelp FoldersAdded = "Added {} from\n{}.\nRestart Weltall to use them.";
		inline constexpr FHelp NotAMod = "Couldn't find a mod or texture pack that Weltall can use.";
		inline constexpr FHelp NotAZip = "That's not a zip file. Extract .7z and .rar files first, then use Add folder.";
	}

	/** The Perfect Works page: the parts of the mod the game takes, from its next start. */
	namespace PerfectWorks
	{
		/** The page's first line, which the cursor passes over. */
		inline constexpr FWords Notice = "Restart to apply changes";
		inline constexpr FRow Enabled{"Perfect Works", "Uses Perfect Works Build from the Mods folder."};
		/** The same where it was added through the device's file picker. */
		inline constexpr FHelp EnabledPicked = "Uses Perfect Works Build.";
		inline constexpr FWords Story = "Story";
		inline constexpr FRow Script{"Script", "Uses the Perfect Works translation for names and dialogue."};
		inline constexpr FRow StoryMode{"Story mode", "Perfect Works' story mode: easy fights and no random battles on the field."};
		inline constexpr FRow Music{"Music", "Plays Perfect Works' new music in some scenes."};
		inline constexpr FWords Gameplay = "Gameplay";
		inline constexpr FRow Party{"Party and items", "Perfect Works' stats and abilities for the party, its items and its battle rules."};
		inline constexpr FRow Enemies{"Enemies", "Perfect Works' stats and AI for some enemies and bosses."};
		inline constexpr FRow Arena{"Battling", "Perfect Works' rebalanced Battling. Expert also adjusts it for two players."};
		inline constexpr std::array<FWords, 3> ArenaValues{"Original", "Basic", "Expert"};
		inline constexpr FWords Graphics = "Graphics";
		inline constexpr FRow Portraits{"Portraits", "Perfect Works' portraits. Resized is for 4:3. Portrait packs need Original."};
		inline constexpr std::array<FWords, 3> PortraitValues{"Original", "Fixed", "Resized"};
		inline constexpr FRow Roni{"Roni's portrait", "Uses Perfect Works' portrait of Roni."};
		inline constexpr FRow Emeralda{"Emeralda", "Uses Perfect Works' fix for Emeralda's sprites when she sits down in the cafe."};
		inline constexpr FRow TitleScreen{"Title screen", "Uses Perfect Works' title screen."};
		/** A part's values with the mod's on, then the game's own. */
		inline constexpr std::array<FWords, 2> ModValues{"Perfect Works", "Original"};
		inline constexpr std::array<FWords, 2> FixValues{"Fixed", "Original"};
	}

	/** The Italian translation's page: its patcher's two choices and its movie patches, from the game's next start. */
	namespace Italian
	{
		inline constexpr FWords Notice = "Restart to apply changes";
		inline constexpr FRow Enabled{"Italian", "Plays your USA discs in Italian. Perfect Works stays off while this is on."};
		inline constexpr FRow Voices{"Voices", "The voices in battle and in the card game."};
		inline constexpr std::array<FWords, 2> VoiceValues{{{"English", "English voices"}, {"Japanese", "Japanese voices"}}};
		inline constexpr FRow Commands{"Commands", "Japanese swaps Circle and Cross, and Square and Triangle, in prompts too."};
		inline constexpr std::array<FWords, 2> CommandValues{{"US", {"Japanese", "Japanese buttons"}}};
		inline constexpr FRow Movies{"Movies", "Subtitled movies from the translation, with English or Japanese voices."};
		inline constexpr std::array<FWords, 3> MovieValues{"Original", {"English", "English voices"}, {"Japanese", "Japanese voices"}};
	}

	namespace Assets
	{
		inline constexpr FRow External{"External assets", "Uses your files from the Assets folder in place of the ones on your discs."};
		inline constexpr FRow Capture{"Capture textures", "Saves textures as the game draws them, for any the export misses. Turn off when done."};
		/** The texture packs' kinds of picture, in FTexturePackKinds' order. */
		inline constexpr std::array<FRow, 6> PackKinds{{
			{"Pack text", "Uses your texture pack's text and font."},
			{"Pack portraits", "Uses your texture pack's portraits."},
			{"Pack menus/HUD", "Uses your texture pack's menus, windows and battle HUD."},
			{"Pack characters", "Uses your texture pack's character sprites."},
			{"Pack scenery", "Uses your texture pack's maps and backgrounds."},
			{"Pack models/FX", "Uses your texture pack's Gears, 3D models and effects."},
		}};
		inline constexpr FRow Textures{"Export textures", "Saves every texture as a PNG file you can edit. Existing files are kept."};
		inline constexpr FRow Text{"Export text", "Saves the game's text and font as files you can edit. Existing files are kept."};
		inline constexpr FRow Export{"Export disc files", "Copies every file on your discs to the Assets folder. Existing files are kept."};
		inline constexpr FRow Music{"Export music", "Saves every song as a WAV file. Needs several GB. Existing files are kept."};
		inline constexpr FRow Cancel{"Cancel export", "Stops the export. Finished files are kept, so you can continue later."};
		inline constexpr FRow Progress{"Export status", "Exports go in the Assets folder. See Docs/Modding.md to edit them."};
		inline constexpr FHelp Failed = "The export didn't finish. Check disk space and permissions, or see the log.";
		inline constexpr std::array<FWords, 6> States{"Ready", "Working", "Done", "Cancelled", "Failed", "Unavailable"};
		/** The packs' heading, and each pack's help: its name is the row's label. */
		inline constexpr FWords Packs = "Texture packs";
		/** The pack's whole name, then what the row does. */
		inline constexpr FHelp Pack = "{}\nUses this pack's pictures. Off keeps the pack without using it.";
	}

	namespace Camera
	{
		inline constexpr FRow Zoom{"Zoom", "How close the camera is on the field. 100% is the original."};
		inline constexpr std::string_view ZoomValue = "{}%";
		inline constexpr FRow Tilt{"Tilt", "The camera's angle on the field, in degrees. 0 is the original."};
		inline constexpr FRow OriginalView{"Original field camera", "Keeps the original camera angles and distance. You can't move the camera freely."};
		inline constexpr FRow Scenes{"Cutscene camera", "Original uses the game's camera in cutscenes. Custom keeps yours where possible."};
		/** The values with the switch on, then off. */
		inline constexpr std::array<FWords, 2> ScenesValues{"Original", "Custom"};
		inline constexpr FRow Follow{"Camera follow", "Steady keeps the party centered. Original lets the camera lag behind."};
		/** The values with the switch on, then off. */
		inline constexpr std::array<FWords, 2> FollowValues{"Steady", "Original"};
		inline constexpr FRow Reset{"Reset camera", "Resets the zoom, tilt and rotation."};
	}

	namespace Fixes
	{
		inline constexpr FWords Label = "Bug fixes";
		inline constexpr std::array<FWords, 3> PresetValues{"Port Enhancements", "Custom", "Original"};
		/** The help of each preset, in the order above. */
		inline constexpr std::array<FHelp, 3> PresetHelp{
			"Fixes the original game's bugs. Press Confirm to choose each fix.",
			"Press Confirm to choose each fix yourself.",
			"Plays exactly like the original, bugs included. Press Confirm to choose each fix.",
		};
		/** A fix's value, on and off. */
		inline constexpr FWords FixOn = On;
		inline constexpr FWords FixOff = "Original";
	}

	/** The Custom Fixes list: its headings, then each fix's label and help. */
	namespace FixGroups
	{
		inline constexpr FWords Field = "Field";
		inline constexpr FWords Sound = "Sound";
		inline constexpr FWords Loading = "Loading saves";
		inline constexpr FWords Menus = "Menus";
		inline constexpr FWords Battle = "Battle";
		inline constexpr FWords WorldMap = "World map";
		inline constexpr FWords Arena = "Arena";
	}

	namespace Fix
	{
		inline constexpr FRow HpRecovery{"Event HP recovery", "Events that heal the party restore HP. Original: some restore EP instead."};
		inline constexpr FRow InstantFades{"Instant fades", "Instant screen fades work every time. Original: some leave the screen black."};
		inline constexpr FRow SlowFades{"Slow fade-ins", "Slow fade-ins from black play in full. Original: the start is cut off."};
		inline constexpr FRow MovieMapChange{"Map change at movies", "The next map waits for the movie to end. Original: the game can get stuck."};
		inline constexpr FRow GearAnimations{"Gear animations", "Every part of a Gear moves. Original: some parts can freeze."};
		inline constexpr FRow ScrollingTextures{"Scrolling textures", "Scrolling textures loop smoothly. Original: some jump."};
		inline constexpr FRow EntryCamera{"Camera on map entry", "The camera starts at the right angle on a new map. Original: it swings into place."};
		inline constexpr FRow ScreenShakes{"Screen shakes", "Each screen shake fades out in its own time. Original: some end early or late."};
		inline constexpr FRow Ladders{"Ladders", "Characters who can't climb look normal on ladders. Original: garbled sprites."};
		inline constexpr FRow BledavikHotel{"Bledavik hotel", "The hotel charges per party member. Original: a party of two pays for three."};
		inline constexpr FRow RamsusShip{"Ramsus's ship", "The ship's hum plays at its intended volume. Original: at full volume."};
		inline constexpr FRow LacanMemories{"Lacan's memories", "Background sounds fade out for the monologue. Original: they keep playing."};
		inline constexpr FRow SceneChanges{"Scene changes", "Characters stay until the screen is dark. Original: some vanish too soon."};
		inline constexpr FRow TownMistakes{"Town mistakes", "Fixes small mistakes in towns, such as how Emeralda sits in a cafe."};
		inline constexpr FRow WidescreenCharacters{"Widescreen characters", "Characters outside the 4:3 area keep moving. Original: they stand still."};
		inline constexpr FRow PartySprites{"Party sprites", "Party members always use their own sprites. Original: parts of others can show."};
		inline constexpr FRow RpsHelp{"Rock-paper-scissors", "Lose three times to the man in Lahan and his wife offers to help."};
		inline constexpr FRow ScenePictures{"Scene pictures", "Painted backdrops fill screens up to 21:9. Original: black at the sides."};
		inline constexpr FRow WidescreenStaging{"Widescreen staging", "Characters waiting for their cue stay out of view on wide screens. Original: some show."};
		inline constexpr FRow MoonGlow{"Moon glow", "The moon's glow fades into the sky. Original: it has a dark square around it."};
		inline constexpr FRow SpriteFrames{"Sprite alignment", "Sprite parts such as Fei's arm stay attached. Original: some are a few pixels off."};
		inline constexpr FRow SwimStroke{"Swimming stroke", "Bart keeps swimming fast past the waterway's exits. Original: he can slow down."};
		inline constexpr FRow SilentSongs{"Silent song starts", "A song that starts silent doesn't mute the next one. Original: it does."};
		inline constexpr FRow SoundPanning{"Sound panning", "Sounds that move across stop where they should. Original: they can stop elsewhere."};
		inline constexpr FRow HighNotes{"High notes", "Notes above the sound chip's range play as its highest. Original: they come out low."};
		inline constexpr FRow GearWeight{"Gear weight", "Gear weight penalties are right after loading. Original: they use older data."};
		inline constexpr FRow GearDeathblows{"Gear Deathblows", "Pilots have their own Gear's Deathblows after loading. Original: another Gear's."};
		inline constexpr FRow AgilityShown{"Agility display", "Status shows agility as battles use it, 16 at most. Original: it can show more."};
		inline constexpr FRow DeathblowBar{"Deathblow bar", "A Deathblow at 100% shows a full bar. Original: the bar is empty."};
		inline constexpr FRow BillyAmmo{"Billy's ammo", "Ammo you unequip keeps its shots. Original: shots can be lost."};
		inline constexpr FRow EtherHealing{"Ether healing", "Ethers heal and cost the same in menus as in battle. Original: as the basic Ether."};
		inline constexpr FRow FixFrameHp{"Fix Frame HP", "Repairs the user's own Gear. Original: it checks the first member's Gear."};
		inline constexpr FRow NamesEndingInS{"Names ending in s", "Names keep their final s. Original: Crescens shows as Crescen."};
		inline constexpr FRow MemberChangeEp{"EP in Member Change", "Member Change says EP, like every other screen. Original: it says MP."};
		inline constexpr FRow ShopPointer{"Shop pointer", "The pointer sits next to Buy, Sell and Exit. Original: it covers the words."};
		inline constexpr FRow GearShopParts{"Gear shop parts", "The Gear shop counts every part's bonus. Original: it misses some at first."};
		inline constexpr FRow GearShopPace{"Gear shop pace", "The Gear in the shop turns at normal speed. Original: three times faster."};
		inline constexpr FRow SellingEquipped{"Selling equipped items", "Stats change as soon as you sell equipment you're wearing. Original: only later."};
		inline constexpr FRow NewGameClock{"New game play time", "Play time starts at zero in a new game. Original: when the console was turned on."};
		inline constexpr FRow InfinityChance{"Infinity chance", "An undamaged Gear's Infinity chance is the same in every slot. Original: it varies."};
		inline constexpr FRow ItemBuffs{"Item buffs", "How long an item's buff lasts depends on who used it. Original: on the last action."};
		inline constexpr FRow EpAtLevel99{"EP at Ether level 99", "EP keeps growing at Ether level 99. Original: it stops growing there."};
		inline constexpr FRow EtherBuffs{"Ether buffs", "Ether buffs work with any element. Original: some elements block them."};
		inline constexpr FRow BuffsWearOff{"Buffs wear off", "Atk, ACC and EV UP end after their turns. Original: they last the whole battle."};
		inline constexpr FRow DefUpOnFoot{"Def UP on foot", "Def UP raises defense by half on foot. Original: it does nothing on foot."};
		inline constexpr FRow DefDownOnFoot{"Def DOWN on foot", "Def DOWN lowers defense by a third on foot. Original: it does nothing on foot."};
		inline constexpr FRow MissedStatusMoves{"Missed status moves", "A status move that misses doesn't restart the status's timer. Original: it does."};
		inline constexpr FRow ImmunityItems{"Igissol, Aegissol", "Igissol and Aegissol give their immunities. Original: they do nothing."};
		inline constexpr FRow GearElements{"Gear element changes", "A Gear's element change wears off. Original: it stays and removes other statuses."};
		inline constexpr FRow GearStop{"Gear Stop", "Attacks can't miss a Gear while it's stopped. Original: for the rest of the battle."};
		inline constexpr FRow GearPowerLoss{"Gear PWR loss", "PWR loss lowers a Gear's attack until cured. Original: it does nothing."};
		inline constexpr FRow LargeGearNumbers{"Large Gear numbers", "Gear damage and healing over 65,535 count in full. Original: they restart from 0."};
		inline constexpr FRow Counters{"Counters", "Counters don't stop group attacks or hit other enemies. Original: they can."};
		inline constexpr FRow LastBossHp{"Last boss's HP", "The last boss's final form has its intended HP. Original: slightly less."};
		inline constexpr FRow DeusFirstFight{"Deus's first fight", "Deus's attack on one Gear can't freeze the game. Original: it sometimes does."};
		inline constexpr FRow EtherGuns{"Billy's ether guns", "Ether guns fire the element of the loaded ammo. Original: always wind and fire."};
		inline constexpr FRow HiddenEnemies{"Hidden enemies", "An enemy that reveals itself stays in its group. Original: the group breaks up."};
		inline constexpr FRow WeaponTrails{"Weapon trails", "Weapon trails blend into the scene. Original: they cover what's behind them."};
		inline constexpr FRow SpellLighting{"Spell lighting", "Spells without lighting of their own use the stage's. Original: the last one used."};
		inline constexpr FRow StageColors{"Stage colors", "Color effects keep the stage's own colors. Original: flames can change color."};
		inline constexpr FRow BattleEvents{"Battle events", "Everyone joins in scripted battle events. Original: someone can be skipped."};
		inline constexpr FRow EventDefeats{"Event defeats", "Losing a scripted battle counts as a defeat. Original: it can end differently."};
		inline constexpr FRow BattleTextArrow{"Battle text arrow", "The arrow in battle text boxes looks like the field's. Original: narrow and flipped."};
		inline constexpr FRow Landmarks{"Landmarks after battle", "Story landmarks stay after a battle. Original: they're gone until you come back."};
		inline constexpr FRow SeaBlastSound{"Sea blast sound", "The explosion over the sea has all of its sound. Original: part is cut off."};
		inline constexpr FRow MahanonFalls{"Mahanon's falls", "Mahanon's waterfalls show all of their spray. Original: they look thinner."};
		inline constexpr FRow OverlappingTrees{"Overlapping trees", "Overlapping trees stay in order. Original: they swap as the camera moves."};
		inline constexpr FRow CpuRangedMoves{"CPU ranged moves", "The CPU weighs each ranged move by its own strength. Original: by the next move's."};
		inline constexpr FRow PracticeOpponents{"Practice opponents", "Easy, Normal and Hard opponents fight at that level. Original: at the menu's level."};
		inline constexpr FRow PracticeFrameRate{"Practice frame rate", "Practice runs at the frame rate shown. Original: it runs slower."};
	}

	namespace Controls
	{
		inline constexpr FWords Device = "Device";
		inline constexpr FWords Keyboard = "Keyboard";
		inline constexpr FWords Controller = "Controller";
		inline constexpr FWords ButtonsHeading = "Buttons";
		inline constexpr FWords CameraHeading = "Camera";

		/** Each PlayStation button's row, named by what it does first, with what it does: one line, as are the keys' rows after them. */
		inline constexpr FRow Up{"Up", "Move up."};
		inline constexpr FRow Down{"Down", "Move down."};
		inline constexpr FRow Left{"Left", "Move left."};
		inline constexpr FRow Right{"Right", "Move right."};
		inline constexpr FRow Confirm{"Confirm", "Confirm, talk, fierce attack."};
		inline constexpr FRow Cancel{"Cancel", "Cancel, run or walk."};
		inline constexpr FRow Menu{"Menu", "Open the menu, strong attack."};
		inline constexpr FRow Jump{"Jump", "Jump, weak attack."};
		inline constexpr FRow CameraLeft{"Camera left", "Turn camera, slow battle."};
		inline constexpr FRow CameraRight{"Camera right", "Turn camera, speed up battle."};
		inline constexpr FRow GearLeft{"Gear L", "With Gear R: enter/exit Gear."};
		inline constexpr FRow GearRight{"Gear R", "With Gear L: enter/exit Gear."};
		inline constexpr FRow Pause{"Pause", "Pause the game."};
		inline constexpr FRow Map{"Map", "Show the map."};
		/** The port's own keys, beside the buttons. */
		inline constexpr FRow MessageLog{"Message log", "Read recent dialogue again."};
		inline constexpr FRow DeathblowList{"Deathblow list", "See Deathblows during battle."};
		inline constexpr FRow SpeedUp{"Speed up", "Battle and Field fast-forward."};
		inline constexpr FRow SlowDown{"Slow down", "Step back to normal speed."};
		/** The free camera's rows. */
		inline constexpr FRow Rotate{"Rotate", "Turn the camera."};
		inline constexpr FRow Tilt{{"Tilt", "Tilt the camera"}, "Tilt the camera up or down."};
		inline constexpr FRow Zoom{"Zoom", "Zoom the camera in or out."};
		inline constexpr FRow ResetCamera{"Reset camera", "Reset the zoom and rotation."};
		/** The save states' rows. */
		inline constexpr FWords StatesHeading = "Save states";
		inline constexpr FRow SaveState{"Save state", "Save to the current slot."};
		inline constexpr FRow LoadState{"Load state", "Load the current slot."};
		inline constexpr FRow NextSlot{"Next slot", "Switch to the next slot."};
		inline constexpr FRow PreviousSlot{"Previous slot", "Switch to the previous slot."};
		/** A key row's second line: the rows that clear and swap, by their labels. */
		inline constexpr FWords ClearAndSwap = "{}: clear, {}: swap.";

		/** The help's "{}": the Cancel row's label. */
		inline constexpr FRow AlwaysRun{"Always run", "Runs without holding a button. Hold {} to walk."};
		inline constexpr FRow AnalogMovement{"Analog movement", "Move in any direction with the stick. Push it lightly to walk."};
		/** The help's "{}": the Confirm row's label. */
		inline constexpr FRow WalkIntoDoors{"Walk through doors", "Doors open when you walk into them. When off, press {}."};
		inline constexpr FRow StopAtDoors{"Pause after doors", "How long to wait after a door while holding a direction. Off is the original."};
		/** The pause's value: "{}" its seconds, to a tenth. */
		inline constexpr std::string_view DoorPauseSeconds = "{} s";
		inline constexpr FRow OriginalButtonIcons{"Original PSX icons", "Shows PlayStation button icons. Your buttons don't change."};
		inline constexpr FRow ControllerIcons{"Controller icons", "Which controller's icons to show, when Original PSX icons is off."};
		/** In EControllerIcons's order. */
		inline constexpr std::array<FWords, 5> ControllerIconsValues{"Automatic", "Xbox", "PlayStation", "Nintendo", "Steam Deck"};
		inline constexpr FRow ButtonLayout{"Button layout", "Swaps Confirm and Cancel. Japan swaps Jump and Menu too."};
		/** In EButtonLayout's order. */
		inline constexpr std::array<FWords, 3> ButtonLayoutValues{"USA", "Circle confirms", "Japan"};
		/** What the layout's row tells when a pair the player bound keeps its buttons. */
		inline constexpr FWords OwnButtonsKept = "Your own buttons are kept.";
		inline constexpr FRow CameraButtons{"Camera buttons", "What Camera left and right do. On-screen buttons always rotate."};
		/** In ECameraButtons' order. */
		inline constexpr std::array<FWords, 2> CameraButtonsValues{"Rotate", "Zoom"};
		inline constexpr FRow MouseSensitivity{"Mouse sensitivity", "How fast the mouse turns the camera."};
		inline constexpr FRow StickSensitivity{"Stick sensitivity", "How fast the stick turns the camera."};
		/** The touch screen's pad. */
		inline constexpr FWords TouchHeading = "Touch screen";
		inline constexpr FRow TouchMovement{"Movement", "Move with an on-screen d-pad or analog stick."};
		/** In ETouchMovement's order. */
		inline constexpr std::array<FWords, 2> TouchMovementValues{"D-pad", "Stick"};
		inline constexpr FRow TouchOpacity{"Opacity", "How visible the on-screen buttons are."};
		inline constexpr FRow TouchVibration{"Vibration", "Vibrates when you press an on-screen button."};

		/** What differs between the keyboard, first, and a controller: the reset row's label, its help, and what it says when done. */
		inline constexpr std::array<FWords, 2> ResetDevice{"Reset keys", "Reset buttons"};
		inline constexpr std::array<FHelp, 2> ResetHelp{"Restores the default keys.", "Restores the default buttons."};
		inline constexpr std::array<FWords, 2> DeviceReset{"Default keys restored.", "Default buttons restored."};
		/** Listening for a key: what to press, then how to stop. */
		inline constexpr std::array<FWords, 2> PressKey{"Press a key.", "Press a button."};
		inline constexpr FWords PressShortcut = "Press a key or a button,";
		inline constexpr FWords PressChord = "or hold one and press another.";
		inline constexpr FWords StopListening = "Press Esc or wait to cancel.";
		inline constexpr std::array<FWords, 2> CannotClear{"You need at least one key.", "You need at least one button."};
		/** Listening for an axis: the way asked for, on the mouse and on a stick. */
		inline constexpr FWords MoveMouseRight = "Move the mouse right.";
		inline constexpr FWords MoveMouseUp = "Move the mouse up.";
		inline constexpr FWords TurnWheelUp = "Turn the wheel up.";
		inline constexpr FWords PushStickRight = "Push a stick right.";
		inline constexpr FWords PushStickUp = "Push a stick up.";

		/** What a key action told: "{}" the row whose only key it is. */
		inline constexpr FWords OnlyKey = "In use for {}.";
		inline constexpr FWords Inverted = "Direction inverted.";
	}

	namespace Saves
	{
		inline constexpr FRow Import{"Import saves", "Copies saves from a memory card image or save file to one of your cards."};
		inline constexpr FRow Export{"Export card", "Saves a card as a memory card image for emulators, in the Cards folder."};
		/** A card's name: its number. */
		inline constexpr FWords Card = "Card {}";

		/** The file browser: the drives' list, the folder above, a folder or drive's value, and a folder with nothing to show. */
		inline constexpr FWords Drives = "Drives";
		inline constexpr FRow Up{"..", "Up one folder."};
		inline constexpr FWords Folder = "Folder";
		inline constexpr FWords Drive = "Drive";
		inline constexpr FWords NoFolders = "No folders";

		/**
		 * Where a computer's folder dialog chooses the disc folder: the row (its value the folder's name, or none), its help
		 * while the dialog is open, and where the computer has no dialog.
		 */
		inline constexpr FRow DiscFolder{"Disc folder", "Another folder to read disc images from, besides Games. They stay where they are."};
		inline constexpr FWords NoDiscFolder{"None", "No folder chosen"};
		inline constexpr FHelp ChoosingDiscFolder = "Choose the folder in the window that opened.";
		inline constexpr FHelp NoFolderDialog = "Put your discs in the Games folder, or set discs.folder in Settings.txt.";

		/** The import: the card the saves go into, the copy (its "{}" how many), and each save picked. */
		inline constexpr FRow Into{"Copy to", "The card to copy the saves to. They keep their slot numbers."};
		inline constexpr FRow Copy{"Copy {}", "Press Confirm to copy."};
		inline constexpr FWords OneSave = "1 save";
		inline constexpr FWords ManySaves = "{} saves";
		/** The copy's value and help when it would replace saves: how many, then the card and the saves' numbers. */
		inline constexpr FWords Overwrites = "Replaces {}";
		inline constexpr FHelp OverwriteHelp = "Replaces saves on {}:\n{}\nPress Confirm twice to copy.";
		/** The same after the first Confirm. */
		inline constexpr FHelp OverwriteAsked = "Press Confirm again to replace these saves on {}:\n{}";
		/** A save's help: its number and its play time. */
		inline constexpr FHelp SaveHelp = "Slot {}\nPlay time {}";

		/** What the pages tell after an action: "{}" a count of saves, then a card. */
		inline constexpr FHelp Unreadable = "Couldn't read the file.";
		inline constexpr FHelp NotACard = "Not a memory card image or save file.";
		inline constexpr FHelp NoSaves = "No Xenogears saves found.";
		inline constexpr FHelp CopyFailed = "Couldn't copy a save.";
		inline constexpr FHelp Copied = "Copied {} to {}.";
		inline constexpr FHelp DamagedCard = "A save on this card is damaged. Nothing was exported.";
		inline constexpr FHelp WriteFailed = "Couldn't save the card image.";
		inline constexpr FHelp Exported = "Saved as {}.mcr in the Cards folder.";

		/**
		 * Where the game reaches the device's files only through its file picker (Android): Export card's help there,
		 * then the device's own rows under their heading.
		 */
		inline constexpr FHelp ExportPickedHelp = "Saves a card as a memory card image for emulators.";
		inline constexpr FWords DeviceHeading = "This device";
		inline constexpr FRow AddDiscs{"Add disc images", "Copies disc images to Weltall's folder."};
		inline constexpr FRow AddDiscFolder{"Add disc folder", "Copies new disc images from a folder. For Download, pick a folder inside it."};
		inline constexpr FRow BackUp{"Back up saves", "Saves all your saves to a zip file."};
		inline constexpr FRow Restore{"Restore saves", "Restores your saves from a backup zip file."};
		inline constexpr FRow SaveLog{"Save the log", "Saves a copy of the log for a bug report."};
		/** Restore's help after the first Confirm. */
		inline constexpr FHelp RestoreAsked = "This replaces your saves. Press Confirm again to pick the backup.";

		/** A transfer under way: "{}" the file's number and how many, its name, then how much is copied. */
		inline constexpr FHelp Picking = "Waiting for the file picker.";
		inline constexpr FHelp Copying = "Copying file {} of {}:\n{}\n{}% done";
		/** A folder's disc images found before any is copied: the folder's name, then how many so far. */
		inline constexpr FHelp ScanningDiscs = "Scanning folder:\n{}\n{} disc files found";
		/** What a transfer told at its end: "{}" a count of files, or the file copied out. */
		inline constexpr FWords OneFile = "1 file";
		inline constexpr FWords ManyFiles = "{} files";
		inline constexpr FHelp DiscsCopied = "Copied {} to Weltall's folder.";
		inline constexpr FHelp BackedUp = "Backed up {}.";
		inline constexpr FHelp Restored = "Restored {}.";
		inline constexpr FHelp LogSaved = "Saved a copy of the log.";
		inline constexpr FHelp CardSaved = "Saved {}.";
		/** Why a transfer failed, in ETransferFailure's order from NoRoom (the Modding page's own two empty): "{}" the file's name. */
		inline constexpr std::array<FHelp, 8> Failures{
			"Not enough storage space.",
			"Couldn't read the file\n{}",
			"Couldn't write the file\n{}",
			"That's not a backup of Weltall's saves.",
			"This device has no file picker.",
			"",
			"",
			"No new disc images in that folder.",
		};
	}

	/** The port's words about the player's discs: under the game's disc prompts ("INSERT DISC 2"), and the screen shown without disc 1. */
	namespace Discs
	{
		/** The disc asked for is still not where the game looks for it. */
		inline constexpr FWords NotFound = "Not found in Games.";
		/**
		 * Where the disc asked for is picked through the device's file picker: the copy ("{}" how much is done), the files
		 * picked holding no such disc, the copy failed, and the picker closed with nothing picked.
		 */
		inline constexpr FWords PromptCopying = "Copying: {}%";
		inline constexpr FWords PromptNotPicked = "Not the right disc.";
		inline constexpr FWords PromptNotCopied = "Couldn't copy it.";
		inline constexpr FWords PromptPickAgain = "Confirm to pick it.";

		/** The screen shown while neither disc is there: what is wrong, where the discs go ("{}" the folder), what was found and what not. */
		inline constexpr FWords Missing = "No Xenogears discs found.";
		inline constexpr FWords WhereTheyGo = "Put your disc images (BIN/CUE, CHD, ISO or IMG) in this folder:\n{}\n"
											  "Weltall plays the USA and Japanese versions, and starts as soon as it finds a disc.";
		/** The same where the notice's button Look again has the game look, and where the player reaches the game's folders through the Files app (iOS). */
		inline constexpr FWords WhereTheyGoToLook = "Put your disc images (BIN/CUE, CHD, ISO or IMG) in this folder, then press \"Look again\":\n{}\n"
													"Weltall plays the USA and Japanese versions.";
		inline constexpr FWords WhereInFiles = "In the Files app, open On My iPhone (or On My iPad), then Weltall, then Games, and put your disc images "
											   "(BIN/CUE, CHD, ISO or IMG) there. Then tap \"Look again\".\n"
											   "Weltall plays the USA and Japanese versions.";
		inline constexpr FWords LookAgainButton = "Look again";
		/**
		 * On a computer, after where they go: how to use another folder, with its dialog's button or, where no dialog can open,
		 * the line of the settings' file ("{}"); then the folder chosen ("{}").
		 */
		inline constexpr FWords ChooseFolder = "Or use the button below to choose the folder they're already in. They won't be moved.";
		inline constexpr FWords FolderSetting = "Or write the folder they're already in on the discs.folder line of this file:\n{}";
		inline constexpr FWords ChooseFolderButton = "Choose folder";
		inline constexpr FWords ChosenFolder = "Weltall also looks in your disc folder:\n{}";
		/** A disc found, "{}" its number then its file. */
		inline constexpr FWords Found = "Found disc {}: {}";
		inline constexpr FWords NotUsed = "Not used:";
		/** A file not used, "{}" its name then why. */
		inline constexpr std::string_view NotUsedFile = "{}: {}";
		/** After the files listed, "{}" how many more there are. */
		inline constexpr FWords More = "And {} more.";

		/** Why a file is not used, or what is missing from one that is (FLibraryNote): "{}" a file's name, a reason, a program's name or a disc's number. */
		inline constexpr FWords Eboot = "This is a PSP eboot. Convert it to BIN/CUE.";
		inline constexpr FWords Ecm = "This image is ECM-compressed. Unpack it to its .bin first (unecm).";
		inline constexpr FWords Archive = "This is an archive. Extract the disc image from it.";
		inline constexpr FWords Alcohol = "This is an Alcohol 120% image. Convert it to BIN/CUE.";
		inline constexpr FWords Nero = "This is a Nero image. Convert it to BIN/CUE.";
		inline constexpr FWords DiscJuggler = "This is a DiscJuggler image. Convert it to BIN/CUE.";
		inline constexpr FWords ReplacedByPatch = "Not used, because a patched copy of this disc plays instead.";
		inline constexpr FWords NotPlayStation = "This isn't a PlayStation disc.";
		inline constexpr FWords ChangedUsa = "This is a USA Xenogears disc that was changed. It may be patched or a bad rip.";
		inline constexpr FWords ChangedJapanese = "This is a Japanese Xenogears disc that was changed. It may be patched or a bad rip.";
		inline constexpr FWords AnotherGame = "This isn't a USA or Japanese Xenogears disc (its program is {}).";
		inline constexpr FWords MissingTrack = "Its file {} isn't next to it.";
		inline constexpr FWords UnreadableImage = "Couldn't read it: {}.";
		inline constexpr FWords NotADisc = "This isn't a disc image Weltall can read.";
		inline constexpr FWords CutShort = "This image is incomplete. It may still be copying, or be a bad rip.";
		inline constexpr FWords Patched = "This is a patched copy of disc {}, such as a fan translation. It plays instead of the original.";
		inline constexpr FWords NoMovieSound = "This image works, but has no sound in movies. A full rip (BIN/CUE, or a CHD made from one) does.";

		/**
		 * The same screen where the discs come in through the device's file picker (Android): what to do in place of where
		 * they go, the button that opens the picker, and what the copy tells under it.
		 */
		inline constexpr FWords MissingPicked = "To play, you need your own copy of Xenogears: disc images of the USA or Japanese version or a supported "
												"undub, as BIN/CUE, CHD, ISO or IMG files.\n\n"
												"1. Put the disc images on this device in a folder inside Download, such as Download/Xenogears. You can "
												"connect it to a computer by USB to copy them.\n"
												"2. Tap \"Add folder\" below and pick that folder, or tap \"Add disc images\" and pick the files. For a "
												"BIN/CUE disc, pick its .cue file together with its .bin files. Android doesn't let apps pick the "
												"Download folder itself.\n\n"
												"Weltall copies them to its own folder and starts once both discs are there. You can delete the copies "
												"in Download afterwards.";
		inline constexpr FWords AddButton = "Add disc images";
		inline constexpr FWords AddFolderButton = "Add folder";
		/** A picked folder's disc images found before any is copied: "{}" the folder's name, then how many so far. */
		inline constexpr FWords Scanning = "Scanning {}: {} disc files found";
		/** One disc of the two there: which ("{}" its number, then the other's), and the button that starts with it alone. */
		inline constexpr FWords OneDiscReady = "Disc {} added. Add Disc {} the same way, or tap \"Continue anyway\" to play with just Disc {} for now.";
		inline constexpr FWords ContinueButton = "Continue anyway";
		/** "{}" the file's name, then how much is copied; with several files, its number and how many before. */
		inline constexpr FWords CopyingOne = "Copying {}: {}%";
		inline constexpr FWords CopyingMany = "Copying {} (file {} of {}): {}%";
		/** "{}" a count of files (Saves::OneFile, ManyFiles). */
		inline constexpr FWords Copied = "Copied {}.";
		/** "{}" the file's name, then why (one of Reasons); none named where the picker could not open. */
		inline constexpr FWords NotCopied = "Couldn't copy {}: {}";
		inline constexpr FWords NotCopiedNoName = "Couldn't copy the disc images: {}";
		/** A folder picked with no disc image the Games folder does not hold already: "{}" its name. */
		inline constexpr FWords NoNewDiscs = "No new disc images found in {}.";
		/** Why a transfer failed, in ETransferFailure's order from NoRoom. */
		inline constexpr std::array<FWords, 5> Reasons{
			"not enough storage space.",
			"the file couldn't be read.",
			"the file couldn't be written.",
			"it's not a backup of Weltall's saves.",
			"this device has no file picker.",
		};
	}

	/**
	 * The question asked after the second disc's prompt, where the port has the expanded second disc: its line, its
	 * two answers (the left one, the original's, then the right one, the expanded second disc's, where the pointer
	 * starts), and what each means, shown while the pointer is on it.
	 */
	namespace SecondDisc
	{
		inline constexpr FWords Original = "Original";
		inline constexpr FWords Extended = "Extended";
		/** Extended's help for an expansion of the Mods folder: "{}" its name, then the way to the Modding page to choose another. */
		inline constexpr FHelp ExtendedNamed = "{}\nmakes the narration playable. Press Menu to choose another.";
		inline constexpr FOffer Offer{"Which version of Disc 2?", Original, Extended, "Disc 2 as in the original, with much of it told as narration.",
			"The narrated parts become playable, with new scenes, places and battles."};

		/** The Fixes page's row in a game that tells it extended: Confirm twice tells the rest as the original, for good. */
		inline constexpr FRow Row{"Disc 2", "New scenes play in place of the narration. Press Confirm to switch to the original."};
		/** Its help once Confirm was pressed, and once the game was switched where it stays. */
		inline constexpr FHelp SwitchAsked = "Press Confirm again to switch. You can't switch back to Extended later.";
		inline constexpr FHelp Switched = "Disc 2 plays as the original from here on.";
		/** Told over the game after a load of a save whose expansion cannot be played, as the original's game at its point. */
		inline constexpr FWords ExpansionMissing = "Expansion missing: original Disc 2.";
	}

	/** New Game with a clear save in the stores: a New Game+ from one, and its page of what carries over. */
	namespace NewGamePlus
	{
		inline constexpr FWords No = "No";
		inline constexpr FWords Yes = "Yes";
		inline constexpr FOffer Offer{"Start a New Game+?", No, Yes, "Start a normal new game.", "Choose a clear save, then what to carry over from it."};
		/** The same with no clear save (FPlayerSettings::bNewGamePlusAnyTime). */
		inline constexpr FOffer OfferWithoutSave{"Start a New Game+?", No, Yes, "Start a normal new game.",
			"Start with New Game+'s options. There's no clear save to carry anything over from."};
		inline constexpr FWords Title = "New Game+";
		inline constexpr FWords Reset = "Reset";
		inline constexpr FWords Keep = "Keep";
		inline constexpr FRow Money{"Money", "Keep your money from the clear save."};
		inline constexpr FRow Equipment{"Equipment", "Keep all weapons, armor, accessories and Gear parts, in your inventory."};
		inline constexpr FRow Items{"Items", "Keep your items, except the story's key items."};
		inline constexpr FRow Deathblows{"Deathblows", "Keep each character's Deathblows and progress toward new ones."};
		inline constexpr FRow Levels{"Levels", "Keep levels, stats and abilities. Higher levels also give more AP per turn."};
		/** The story's flag for the 7-AP Deathblows and the gears' Infinity: its row, its two values and the help of each. */
		inline constexpr FWords Limiter = "Limiter";
		inline constexpr FWords Intact = "Intact";
		inline constexpr FWords Removed = "Removed";
		inline constexpr FHelp IntactHelp = "7-AP Deathblows and the Gears' Infinity open up in Shevat, as in the story.";
		inline constexpr FHelp RemovedHelp = "7-AP Deathblows (at level 50) and the Gears' Infinity are open from the start.";
		/** Keep Elly (KeepElly.h): its row, its two values and the help of each. */
		inline constexpr FWords Elly = "Elly";
		inline constexpr FWords Leaves = "Leaves";
		inline constexpr FWords Returns = "Returns";
		inline constexpr FHelp LeavesHelp = "She leaves the party after Golgoda, as in the story.";
		inline constexpr FHelp ReturnsHelp = "She rejoins the party from Merkava on, in her Omnigear Regurus.";
		inline constexpr FRow Start{"Start", "Press Confirm to start the New Game+."};
	}

	/** The screen shown over the game's last picture when it stops, or in its place when it cannot start: what happened, then why. */
	namespace Stop
	{
		inline constexpr FWords Stopped = "The game has stopped.";
		inline constexpr FWords CannotStart = "The game can't start.";
		/** Where the game's log is, "{}" its file. */
		inline constexpr FWords Log = "Details are in the log file:\n{}\n"
									  "Please attach it to your bug report. After you restart the game, the log stays in the same folder for a few "
									  "days, with the date in its name.";
		/** Where the log cannot be reached from outside the game (Android): in place of Log, the button, and what it tells. */
		inline constexpr FWords LogPicked = "Details are in the log. Tap \"Save the log\" to save a copy for your bug report.";
		inline constexpr FWords SaveLogButton = "Save the log";
		inline constexpr FWords LogSaved = "Log saved.";
		/** "{}" why (one of Discs::Reasons). */
		inline constexpr FWords LogNotSaved = "Couldn't save the log: {}";
		inline constexpr FWords SavesKept = "Your saves are safe. Restart the game to continue from your last save.";
		inline constexpr FWords Crashed = "The game has crashed.";
		/** What a report of a crash needs, "{}" the log file and the crash file. */
		inline constexpr FWords CrashFiles = "Please attach these two files to your bug report:\n{}\n{}\n"
											 "After you restart the game, the log stays in the same folder for a few days, with the date in its name.";
		/** Why the game cannot be drawn; the graphics API is Vulkan but on Apple's systems, where there is always one. */
		inline constexpr FWords NoGraphics = "Weltall needs a graphics card that supports Vulkan. Updating your graphics driver may help.";
		inline constexpr FWords GraphicsLost = "The graphics driver stopped responding.";
		/** The last line, "{}" the game's version. */
		inline constexpr std::string_view Version = "Weltall {}";
	}

	/** What the save states' keys tell over the game: "{}" the slot's number, then a play time or a disc's number. */
	namespace States
	{
		inline constexpr FWords Saved = "Saved to slot {}.";
		inline constexpr FWords Loaded = "Loaded slot {}.";
		/** A slot chosen, with its state's play time, or none. */
		inline constexpr FWords Chosen = "Slot {}: {}";
		inline constexpr FWords ChosenEmpty = "Slot {}: empty";
		inline constexpr FWords CannotSave = "Can't save here.";
		inline constexpr FWords NotWritten = "Couldn't save to slot {}.";
		inline constexpr FWords Empty = "Slot {} is empty.";
		inline constexpr FWords OtherVersion = "Slot {} is from another version.";
		inline constexpr FWords Unreadable = "Couldn't read slot {}.";
		inline constexpr FWords NeedsDisc = "Slot {} needs disc {}.";
		/** Its map's scripts are not the ones it was saved with: another release, a translation or a mod. */
		inline constexpr FWords OtherFiles = "Slot {} needs other discs or mods.";
	}

	/** A chapter's title as it begins: its number, a part's letter after it ("57a"), then the title. */
	inline constexpr FWords ChapterLine = "Chapter {}: {}";

	/** The message log's own words. */
	namespace MessageLog
	{
		inline constexpr FWords Empty = "No dialogue yet.";
	}

	/** The Deathblow list's own words. */
	namespace DeathblowList
	{
		inline constexpr FWords Empty = "No Deathblows yet.";
	}

	/** Words on the computer's or the device's own windows: the folder dialog's title, and the button that closes the game on a device. */
	namespace Window
	{
		inline constexpr FWords ChooseDiscFolder = "Choose the folder with your Xenogears disc images";
		inline constexpr FWords Exit = "Exit";
	}
}
