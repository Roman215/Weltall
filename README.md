# Weltall

Weltall is a native port of *Xenogears* (PlayStation, 1998), rebuilt in Unreal Engine 5. It aims to feel like a
modern PC release while keeping the original gameplay intact.

You need your own copy of the game: the USA version, the original Japanese version or RyleFury's English undub
(version 1.01). Weltall doesn't include any game data.

**Status:** The game is playable from start to finish on both discs, including the Battling arena, the movies and the
ending. Its behavior has been checked against the original game's code, automated tests cover every map and story
battle, and I've played it through to the end myself. I fix problems as people report them. See
[Reporting a problem](#reporting-a-problem).

Join the [Discord server](https://discord.gg/R33dND9Wxs) for news, help and builds to test before they're released.

Weltall is not affiliated with or endorsed by the owners of *Xenogears*. All game content and trademarks belong to
their respective owners.

- [What Weltall adds](#what-weltall-adds)
- [Getting started](#getting-started)
- [Supported versions and languages](#supported-versions-and-languages)
- [Playing](#playing)
- [Android](#android)
- [Saves and settings](#saves-and-settings)
- [Reporting a problem](#reporting-a-problem)
- [Development](#development)

## What Weltall adds

Almost everything here can be changed or turned off in Options, on the title screen or in the game's menu.

**Graphics**

- High resolutions and widescreen up to 32:9, with scenery drawn all the way to the edges.
- Smooth motion at any refresh rate, including 120 Hz and above, at the game's original speed.
- Depth sorting that keeps characters, Gears and scenery from flickering or showing through each other.
- Anti-aliasing, sharper or smoother scenery and sprites, upscaled movies, integer scaling and a CRT filter.
- Gears shown as their 3D battle models on the field and the world map.
- Dimmer battle flashes, or none at all.

**Controls and camera**

- Keyboard, mouse and controller support, with rebinding. Button prompts match your controller and your bindings.
- A free camera on the field and the world map: turn, tilt and zoom it with the mouse or the right stick. You can also
  keep the original camera.
- Movement in any direction with an analog stick, always run, and doors that open when you walk into them.

**Playing**

- 2x and 4x battle speed, faster text and auto-advancing text.
- A message log for rereading recent dialogue.
- A Deathblow list you can open in battle, to check button combinations and progress.
- Your own party order, so any character can lead.
- Loading from the menu anywhere, save states, and memory card import and export.
- Sorting on the Items, Equip and Gear parts screens with □.
- A clear save after the ending, and New Game+.
- [RetroAchievements](#retroachievements) support.
- Balance options for experience, gold, random battles and learning Deathblows, plus a story mode where you win
  battles in one hit.
- Separate volumes for music, sound effects, battle voices and movies.
- Fixes for many of the original game's bugs. You can pick which ones to use.
- Menus in English, French, German, Italian, Spanish and Portuguese, and in Japanese or Russian if your discs are.

**Mods**

- Texture packs, including those made for RetroArch's Beetle PSX HW core, and music packs.
- Export of textures, music, text and the font, so you can edit them and load your own versions.
- Expansions that turn Disc 2's narrated parts into scenes you can play.
- Support for parts of the fan mod Perfect Works Build, from your own copy.

[The modding guide](Docs/Modding.md) covers all of this.

## Getting started

1. Download the build for your system from the [releases page](https://github.com/Roman215/Weltall/releases):
   `Windows-x64`, `Linux-x64` or `macOS-SDL`. For phones and tablets, see [Android](#android).
2. Unzip it wherever you like.
3. Put your disc images in the `Games` folder. Subfolders work too.
4. Run `Weltall.exe` on Windows or `Weltall.sh` on Linux. For macOS, see [below](#macos).

**Windows** needs 64-bit Windows 10 or 11 and a DirectX 12 or 11 graphics card. **Linux** needs a 64-bit system with a
Vulkan driver. People have played the Linux build on a Steam Deck and on CachyOS with an AMD graphics card. On **Windows 7**,
use the [SDL version](#sdl-version).

### macOS

The macOS version needs macOS 13.3 or later and runs on both Apple silicon and Intel Macs. I don't have a Mac myself, but a
player has tried it: discs, sound, full screen and a PS5 controller all worked. Please [report](#reporting-a-problem)
anything that doesn't.

The app isn't notarized by Apple, so macOS blocks it the first time. Try to open `WeltallSdl`, then go to
**System Settings → Privacy & Security**, scroll down and click **Open Anyway**. You only have to do this once. Keep the app
in its folder, next to `Games`.

### SDL version

The files with `SDL` in their name are a second version of Weltall that doesn't use Unreal Engine. It's a much smaller
download and plays the same game with the same options, saves and mods. The macOS version is only available this way.

On Windows and Linux, use the normal version unless it doesn't run well on your computer. The SDL version needs a graphics
card with Vulkan support. Start it with `WeltallSdl.exe` on Windows or `WeltallSdl` on Linux.

It also runs on Windows 7: a player reports that it works perfectly on 64-bit Windows 7 SP1 with a GeForce GTX 1650 SUPER.

### Disc images

Weltall reads BIN/CUE, CHD, IMG and ISO files. Use BIN/CUE, or a CHD made from one, if you can. Images that only hold
the data, such as most ISO files, also work, but their movies have no sound. Convert PBP and ECM files to BIN/CUE first.

If your discs are already in another folder, press **Choose folder** on the screen that says no discs were found, or
set **Options → Saves → Disc folder**. Weltall reads them from there without copying them. If no folder window can
open, as in Steam's gaming mode, write the folder on the `discs.folder` line of `Settings.txt` instead.

If you only have one disc in place, you can still start. The game asks for the other one when it needs it, and you can
add it without closing the game.

[RecompLauncher](https://recomplauncher.com) can install Weltall for you too. Pick your disc images there and it sets
the disc folder.

### Updating

Weltall checks GitHub for a new version when it starts, and tells you on the title screen when there is one. The first
row of **Options** then opens the download page. Nothing is downloaded or installed by itself. To turn the check off,
use **Check at startup** at the end of the Display page.

To update, close Weltall, unzip the new version into the same folder and replace the files. Your discs, mods, settings
and saves stay as they are.

### If the screen stays black

Some Windows graphics drivers freeze as a DirectX 12 game starts. Start Weltall again, and it switches to DirectX 11 by
itself. You can also choose either one under **Options → Display → Graphics API**.

## Supported versions and languages

**USA version.** Plays with its English text and voices.

**English undub**, by RyleFury (version 1.01). Plays with English text and Japanese voices, with subtitles in the movies.
If you have both the USA discs and the undub, choose the voices under **Options → Sound & Language → Voices**.
**Subtitles** shows the movies' subtitles always, never, or only with Japanese voices.

**Japanese version** (SLPS-01160 and SLPS-01161). Plays with its own text, voices and movies. ○ confirms and × cancels,
as in the original. It has its own saves, in the `Japan` folder inside `Saves`. Disc 2 expansions need the USA version.

**Fan translations.** Patch your USA discs and put the patched images in `Games`. These have been tested:

- French, by Atelier Traduction (version 1.1), with English or Japanese voices
- Italian, by SadNES cITy (version 1.2.1)
- Spanish, by Romhack Hispano
- Brazilian Portuguese, by TransXeno
- Russian, by RGR and Timber Maniacs
- German, by Helsionium (version 1.03)

Others should work too if they only change text, pictures and movies.

**Mods.** Discs patched with HexBreaker's System ID mod work too. If you'd rather keep your own discs, turn on
**Options → Modding → System ID** to get its transformations.

**Choosing a language.** Weltall plays a translation if it finds one, then the USA version, then the Japanese version.
If you have discs in more than one language, pick one with **Options → Sound & Language → Game language** and restart.
Weltall's own menus follow the game's language. To choose another, use **Options → Sound & Language → Menu language**.

## Playing

### Default controls

| PlayStation | Keyboard | Controller |
|---|---|---|
| Directions | W A S D, arrow keys | D-pad, left stick |
| × | E, Enter | A |
| ○ | Q, Escape | B |
| □ | F | X |
| △ | Space | Y |
| L1, R1 | Tab, R | LB, RB |
| L2, R2 | 1, 4 | LT, RT |
| Start, Select | P, Backspace | Menu, View |
| Message log | L | Left stick click |
| Deathblow list, in battle | C | Right stick click |
| Turn the camera | Mouse | Right stick |
| Zoom | Mouse wheel | Right stick up and down |
| Reset the camera | Middle mouse button | Right stick click |
| Speed up, Slow down | None | None |

With the Japanese version, the keyboard's keys do the same things, but a controller starts with the Japanese layout: ○
confirms, × cancels, □ jumps and △ opens the menu.

These are Xbox button names. On a PlayStation controller, A is ×, B is ○, X is □ and Y is △. On a Switch Pro Controller,
the buttons go by position: B is ×, A is ○, Y is □ and X is △.

You can change all of this under **Options → Controls**. A few settings there are worth knowing:

- **Controller icons** picks which controller's buttons the prompts show, if the automatic choice is wrong.
- **Original PSX icons** always shows the PlayStation buttons.
- **Button layout** can swap Confirm and Cancel, so that ○ confirms. **Japan** also swaps □ and △. The Japanese version starts
  with **Japan**, and you can choose **USA** there too.
- To bind something to two buttons at once, hold one and press the other while setting it. This is handy for save states and
  for changing the speed.

#### Steam Controller

Steam only gives a Steam Controller its game layout in programs started from Steam. If you start Weltall another way, the
controller acts as a mouse and keyboard and Weltall can't see it. To fix this, add `Weltall.exe` (`Weltall.sh` on Linux)
to Steam with **Games → Add a Non-Steam Game to My Library** and start it from there. The same goes for any other
controller that Steam Input manages.

### Speed

In battle, R1 speeds the game up to 2x and 4x, and L1 slows it down again. **Battle speed** sets the speed battles start
at. Story battles always start at normal speed, and timed dialogue stays up long enough to read.

For the rest of the game, turn on **Options → Modding → Field fast-forward**. R1 and L1 then change the speed on the
field and the world map too, cutscenes included. The camera stays on the mouse and the right stick.

If you'd rather keep turning the camera with L1 and R1, set your own buttons under **Options → Controls**: **Speed up**,
**Slow down** or both. L1 and R1 then turn the camera again, and only change the speed in battle. If you set just one of
the two, it goes through all the speeds in turn.

### Party order

Open the menu and press Right from the list of commands. Pick a character with ×, then another to swap them. The first
one leads on the field and the world map. △ brings back the story's order.

Your order is saved with the game. When someone joins or leaves, the party goes back to the story's order, and yours
returns once the same group is together again. Cutscenes and story battles use the story's order.

Later in the story, Citan and Emeralda each get a second look. Press □ on them on the same screen to switch. It
changes their sprites, attack animations and Deathblow names, but not their strength.

To change who is in your party while exploring, turn on **Options → Modding → Party changes**, then hold L2 and press
□. Characters the story needs, or has taken away, stay as they are. That goes for everyone until the story first lets
you choose your party.

### Save states

On the field or the world map, press **F5** to save a state and **F9** to load it. **F6** and **F7** pick one of ten
slots. You can't save a state in dialogue, in a cutscene or while driving a vehicle; go inside the ship first.

A save state may stop working after an update, so keep normal saves too.

### RetroAchievements

You can unlock the game's achievements on [RetroAchievements](https://retroachievements.org) as you play. Choose
**Options → RetroAchievements** and sign in with your account, which is free to create on their site. Weltall doesn't save
your password, and doesn't contact RetroAchievements unless you sign in.

- The same page lists all the achievements with your progress. You can also turn off the unlock message or its sound there.
- Unlocks count as casual (softcore), because RetroAchievements doesn't offer hardcore mode for ports.
- The achievements were made for the USA version. They also work with the undub, translations and the Japanese version, but
  their names and descriptions are always in English.
- If an achievement doesn't unlock when it should, please [report it here](#reporting-a-problem) and not to
  RetroAchievements.

### After the ending

When the ending's last picture appears, wait a few seconds and press Confirm to make a **clear save**. It takes you back
to before the final dungeon with everything you had, and unlocks more options for some characters.

With a clear save, **New Game** also offers **New Game+**. Choose the clear save to use, then choose whether to keep your
money, equipment, items, Deathblows and levels.

To start a New Game+ without a clear save, turn on **Options → Modding → New Game+ anytime**. Nothing carries over, but
its other options are available.

<details>
<summary>What the clear save unlocks (story spoilers)</summary>

The clear save starts aboard the Yggdrasil, with Elly and Regurus available. On the party order screen, press □ on Fei
to play as Id, with his own attacks and red Gears, or on Elly to give her purple hair. Both looks work in New Game+
too.

In New Game+, set **Elly** to **Returns** and she can rejoin you in Merkava, with Regurus. The story's scenes stay as
they were written.

</details>

## Android

The Android version needs a 64-bit phone or tablet with Android 10 or later and Vulkan. It isn't on Google Play. Download
the APK from the [releases page](https://github.com/Roman215/Weltall/releases) and open it on your device.

### If Android won't install it

- Allow your browser or file manager to install apps when Android asks.
- On Samsung devices, turn off Auto Blocker under Settings → Security and privacy.
- If Android blocks it because the developer isn't verified, follow
  [Android's instructions](https://developer.android.com/developer-verification/guides/faq). You may have to allow apps
  from unverified developers in Developer options and wait 24 hours, once.
- You can also install it from a computer with `adb install`.

### Adding your discs

1. Copy your disc images to a folder inside Download, such as `Download/Xenogears`. Android doesn't let apps open the
   Download folder itself.
2. Start Weltall, tap **Add folder** and pick that folder. You can also tap **Add disc images** and pick the files. For a
   BIN/CUE disc, pick the `.cue` file together with its `.bin` files.
3. Weltall copies the discs to its own folder and starts once both are there. To play with just one for now, tap
   **Continue anyway**.

You can then delete the copies in Download. To add more discs later, use **Options → Saves**, or pick the disc when the
game asks for it.

### Touch controls

A PlayStation controller is drawn at the sides of the screen while you play by touch. It hides when you use a controller
or a keyboard. Under **Options → Controls → Touch screen** you can switch to an analog stick, make the buttons more
transparent and turn off vibration.

**Exit** at the bottom of the title menu closes Weltall. Press Home to leave it open and come back later.

### Picture and battery

Two settings under **Options → Display** decide how sharp and how smooth the game looks:

- **Resolution** starts at 1080 lines on faster devices, and at 720 or fewer on others. You can go up to your screen's own.
- **Frame rate** starts at your screen's own rate. A lower one saves battery and keeps the device cooler.

If the game doesn't keep up, turn **Anti-aliasing** off before you lower the resolution. World maps and battles are the
heaviest places to try it in.

### Saves, mods and updates

Android keeps Weltall's folder hidden from computers and other apps, so the menus copy files in and out:

- **Options → Saves → Back up saves** puts all your saves in one zip file, and **Restore saves** brings them back. A zip
  of the `Saves` folder from a computer works too.
- **Options → Modding → Add zip file** and **Add folder** add texture packs and mods. Extract `.7z` and `.rar` files
  first, then add the folder. See [the modding guide](Docs/Modding.md#on-android).

To update, install the new APK over the old one. Your discs, saves, mods and settings stay.

On devices with an Adreno 610, MSAA isn't available. Use **Supersampling** under **Options → Display → Anti-aliasing**
instead.

## Saves and settings

| | Windows | Linux | macOS |
|---|---|---|---|
| Settings | `%LOCALAPPDATA%\Romasters\Weltall` | `~/.config/Romasters/Weltall` | `~/Library/Application Support/Romasters/Weltall` |
| Saves | `%LOCALAPPDATA%\Romasters\Weltall\Saves` | `~/.local/share/Romasters/Weltall/Saves` | `Saves` in the same folder |
| Save states | `%LOCALAPPDATA%\Romasters\Weltall\States` | `~/.local/share/Romasters/Weltall/States` | `States` in the same folder |

The SDL version uses the same folders, so you can switch between the two.

Up to version 1.1.0, these folders weren't inside `Romasters`. Weltall moves them the first time you start 1.1.1 or later. If
you go back to an older version, move them back yourself.

**Portable installation.** To keep everything in the game's folder, close Weltall and create a folder named `Portable`
next to `Games`. The next time it starts, Weltall copies your settings, saves and save states there and uses that copy
from then on. Logs and crash reports go there too.

**Other saves.** **Options → Saves → Import saves** reads PlayStation memory card images and single save files, including
those from emulators. **Export card** writes a card as an `.mcr` file for use in an emulator, in the `Cards` folder inside
`Saves`.

## Reporting a problem

Open an [issue](https://github.com/Roman215/Weltall/issues), or post in `#weltall-feedback` on
[Discord](https://discord.gg/R33dND9Wxs), and describe what you were doing. A save from just before the problem helps a lot.

- **The game stopped with an error message:** attach the log file it names.
- **The game crashed:** zip the newest folder in `%LOCALAPPDATA%\Romasters\Weltall\Saved\Crashes` (Windows) or
  `~/.config/Epic/Weltall/Saved/Crashes` (Linux) and attach it. In a portable installation, look in `Portable/Saved/Crashes`.
- **In the SDL version:** attach the newest file in the `Logs` folder, next to your settings. On Windows, also attach
  `Weltall-crash.dmp` from the same place if there is one.
- **On Android:** use **Save the log** on the error screen, or **Options → Saves → Save the log** after a crash, and
  attach the zip file. If you use ADB, the output of `adb logcat -b crash -d` right after a crash helps as well.

## Development

The core, `Source/WeltallCore`, doesn't depend on Unreal, so you can build and test it on its own. You need CMake 3.25 or
later and a C++20 compiler:

```sh
cd Tests
cmake --preset windows        # or: linux, linux-clang
cmake --build --preset windows
ctest --preset windows
```

Tests that need game data look for your disc images in `Games/` and are skipped without them. Some compare the port's
results with digests of the original code's, which were recorded in an emulated CPU from the same inputs.

### Story additions

Scenes that Weltall adds are plain text files in `Content/Story`. They can patch field scripts and messages, make new
maps from existing ones, change the narration in battles, add places to the world map and name chapters. They use the
original game's instruction names and contain only what's new.

A Disc 2 expansion is a folder in `Mods` with a `mod.txt` and a `disc2` folder of these files. Two examples come with the
game, in `Content/Examples`: a scene before a battle and a short dungeon. **Options → Modding → Extract example scenes**
copies them to `Mods`. **Export Disc 2** writes all of the second disc's scenes as an expansion to start from.
[Docs/Story](Docs/Story/README.md) explains how to write one.

`WeltallMapText` is built with the tests and prints a map from your disc as text, for example `WeltallMapText 613`. Its
output contains the game's own scripts and text, so don't commit it.

### Packaging

`Scripts/package.py` builds packages from a commit. It needs a source build of Unreal Engine 5.8. Set `UE_ROOT` to it in
the environment or in a `local.env` file at the root of the repository.

```sh
python Scripts/package.py                     # Development
python Scripts/package.py DebugGame Shipping  # any of DebugGame, Development, Shipping
python Scripts/package.py --platform Linux    # needs the engine's toolchain in LINUX_MULTIARCH_ROOT
python Scripts/package.py --platform Android  # see below
python Scripts/package.py --archive Shipping  # also writes a release zip and its debug symbols
```

Packages go to `out/builds/<Configuration>/<Platform>`, and archives to `out/releases`. Your disc images are linked into
the package's `Games` folder, but never put in an archive. Windows and Linux packages include a `recomplauncher.json` for
RecompLauncher.

**Android** also needs:

- the Android SDK in `ANDROID_HOME`, NDK r27c in `NDKROOT` and JDK 21 in `ANDROID_JAVA_HOME`
- [the input patch](Scripts/UnrealAuxiliaryButtons.patch), applied to Unreal Engine 5.8.2 with `git apply`, for extra
  controller buttons
- a keystore in `ANDROID_KEYSTORE`, with a key named `weltall` and its password in `ANDROID_KEYSTORE_PASSWORD`. Shipping
  packages can't be built without it. Later versions have to be signed with the same key to install as updates.

The build makes an APK for devices and one for the emulator. The script tests the second one on the emulator that's
running, or on the virtual device named in `ANDROID_AVD`, with the disc image in `ANDROID_CHECK_DISC`.

**The SDL version** is a CMake project in `Source/WeltallSdl`. It needs CMake and the Vulkan SDK, and downloads SDL itself.
`python Scripts/package_sdl.py` builds its Windows and Linux packages. The macOS app is built on GitHub by
`.github/workflows/apple.yml`.

`python Scripts/release.py 1.1.4` builds all Shipping packages from a pushed commit whose `ProjectVersion` matches, adds the
macOS app GitHub built from the same commit, and creates a draft release on GitHub with the downloads and the release notes.
It uses the GitHub CLI. `python Scripts/release.py 1.1.4-test1 --archives-only` builds a version for testers instead and
only writes its files to `out/releases`.

## Credits

Several of Weltall's bug fixes follow fixes first made in the fan mod
[Perfect Works Build](https://github.com/PWBuild-Team/Perfect_Works_Build). If you add your own copy of the mod, Weltall
also recreates its changes to the game's code: the battle dialogue windows, the rebalanced party and items, and the
Battling arena modes.

Weltall is not affiliated with or endorsed by the Perfect Works Build team. If something from the mod doesn't work in
Weltall, please report it here and not to them.

Support for the [Xenogears HD](https://github.com/Vermili0n/xenogears-hd) texture pack follows how its own program, by
Vermili0n, finds and draws the pack's pictures.

The System ID option is based on [System ID](https://www.youtube.com/watch?v=Ka8zPPBbkW8), a Xenogears mod by HexBreaker,
who came up with its transformations and made them for the original game.

## License

Weltall's code is under the MIT License; see `LICENSE`. Third-party code keeps its own licenses, listed in
`ThirdPartyNotices.md`. This license covers only Weltall, not *Xenogears*, its game content or its trademarks.

## Support

If you'd like to support Weltall or my future ports, you can do so through
[GitHub Sponsors](https://github.com/sponsors/Roman215) or [Ko-fi](https://ko-fi.com/roman215).
