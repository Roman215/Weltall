# Weltall

Weltall is a native port of *Xenogears* (PlayStation, 1998), rebuilt in Unreal Engine 5. The goal is to
make the game feel like a modern PC release while keeping the original gameplay intact.

You'll need your own copy of the USA release or a supported English undub. Weltall doesn't include
any game data. Put your disc images in the `Games` folder and the game will find them automatically.
Raw images (BIN/CUE, raw IMG and CHD made from them) preserve movie audio. Images containing only 2048-byte data
sectors, such as ISO, also work, but their movies are silent. Convert PBP,
ECM or other formats to BIN/CUE first. You can add Disc 2 while the game is running when it asks for
it. You can also start with only Disc 2, as on the PlayStation, to load your Disc 2 saves.

The undub plays with English text and Japanese voices, and its subtitles appear in the movies. If you
have both versions, choose which voices you hear under **Options → Sound → Voices**. **Options → Sound →
Subtitles** can also show the subtitles with the English voices, or turn them off. If you have Perfect
Works Build too, **Subtitles from** picks the undub's subtitles or the mod's. The Sound page shows what it
found, and says what you need for anything that's missing. Japanese retail discs aren't playable, but
you can dump their files (see [the modding guide](Docs/Modding.md)).

Fan translations that only change the game's text, pictures and movies also play, such as the Spanish
translation by Romhack Hispano. So do the French translation by Atelier Traduction (version 1.1), with
English or Japanese voices, and the Italian translation by SadNES cITy (version 1.2.1), with its subtitled
movies. Patch your USA discs and put the patched images in `Games`. If the originals
are there too, the patched ones play. Weltall's own screens, such as Options, stay in English.

**Status:** Both discs are playable, including field exploration, character and Gear battles, the
world map, menus, the Battling arena and movies. Gameplay behavior has been checked against the
original game's code. I've finished my own playthrough, including the ending and a clear save.
Automated tests have run every map and story battle, along with long stretches of the story
from save to save. You can play from start to finish, and I'm fixing reported issues as
they come in. See [Reporting a problem](#reporting-a-problem) for where to find logs and crash reports.

## What Weltall adds

- **Higher resolutions and widescreen** up to 32:9, with scenery extending beyond the original 4:3 view.
  On a 4:3 display, choose **Options → Display → Aspect ratio → 4:3** and turn off **Integer scaling**
  to fill the screen.
- **Field compass placement** under Options → Display. Choose 4:3, 16:9, 21:9, Screen or Off.
  The default is 16:9. A choice wider than the game picture uses its edge. With touch controls visible,
  the compass uses its original placement.
- **Smooth motion at any refresh rate**, including 120 Hz and above, without changing the game's pace.
- **A free camera** on the field and world map, with rotation, tilt and zoom using a mouse or right stick.
  Turn on **Options → Camera → Original field camera** to use the game's own field views throughout play and cutscenes.
- **Per-pixel depth sorting** to fix characters, Gears and scenery clipping or flickering over each other.
- **Graphics options** for sharper or smoother scenery and sprites, anti-aliasing, upscaled movies, a CRT filter and
  integer scaling.
- **Softer battle flashes**, or none at all, for the bright screen flashes from attacks and Ether.
- **Separate volumes** for the music, sound effects, battle voices and movies, plus a master volume.
- **3D Gears** on the field and world map, using their battle models, plus full-size party sprites in Gear areas.
- **Battle speeds of 2x and 4x**, and faster text up to instant. Story battles start at normal speed. Press R1
  (Camera right) to speed them up. Timed dialogue still leaves you time to read it.
- **Optional field fast-forward** under **Options → Modding → Balance → Field fast-forward**. Use R1 and L1 to
  step through 1x, 2x and 4x on the field and world map, including in-game scenes. While enabled,
  use the right stick or mouse to move the camera. Menus and prerecorded movies play at normal speed.
- **Balance options** to earn anywhere from no experience and gold (for a low-level game) up to four times as much,
  to have fewer random battles, more of them, or none at all, and to learn Deathblows by practice alone, without
  their level requirements. **Battle rules** and **Arena rules** play by rebalanced rules for battles, items and
  Gear parts, and for the Battling arena, made for rebalanced game data.
- **Optional party changes during free play**: enable **Options → Modding → Party changes**, then hold L2 and
  press Square (the bound Gear L and Menu controls). Story member locks still apply.
- **Chapter titles** displayed when each chapter begins.
- **Custom party order**, so any character can lead the party, and a choice of looks for Citan and Emeralda later
  in the story (see below).
- **Always run**, **analog movement** that walks in any direction and slowly with a light push of the stick, and
  doors that open when you walk into them.
- **Keyboard, mouse and controller support**: Xbox, PlayStation and Switch Pro controllers and most other
  gamepads, with rebinding and controller hot-plugging. Button prompts match your current bindings.
- **An Android version** for phones and tablets, with a PlayStation controller drawn on the screen (see
  [Android](#android)).
- **Save options** to load from the menu anywhere, import PlayStation memory-card or emulator saves, and export
  memory-card images, plus save states on the field and world map.
  **Options → Display → Save/load animation** shows the original memory-card bar and sounds when saving or loading
  from File: **Original** takes as long as a real memory card, or pick 1, 2 or 3 seconds. It's Off by default.
- **A clear save and New Game+**, with a choice of what to carry over and additional character and party options
  for repeat playthroughs (see below).
- **Fixes for bugs in the original game**.
- **Modding options** to export the game's textures as PNG, its music as WAV and its text and font to edit, dump
  the disc's files, and load your replacements from the `Assets` folder, including texture packs made for
  RetroArch's Beetle PSX HW core. You can also use parts of the fan mod Perfect Works Build from your own copy. See
  [the modding guide](Docs/Modding.md) for the details.

You can adjust these in Options from the title screen or in-game menu, including switching back to the
original behavior.

Disc 2's narrated sections can be turned into playable sequences, as expansions shared as mods. The
downloads include two example scenes, which Options → Modding → Extract example scenes copies into the
`Mods` folder; [Writing an expansion](Docs/Story/writing-an-expansion.md) explains how to write your own.

Weltall is not affiliated with or endorsed by the owners of *Xenogears*. All game content and
trademarks belong to their respective owners.

## Playing

Download the build for your system (`Windows-x64` or `Linux-x64` in the file name) and unzip it wherever you want.
Put the USA or undub disc images in the `Games` folder (subfolders work too), then run `Weltall.exe` on Windows or
`Weltall.sh` on Linux. Windows requires 64-bit Windows 10 or 11 and a DirectX 12 graphics card. Linux requires a
64-bit system with a Vulkan graphics driver. If neither disc is there, the game shows where it looked and what
it found, then starts once you add one. If you start with only Disc 2, the game asks for Disc 1 when you
choose New Game or load a Disc 1 save, as the original does. For phones and tablets, see
[Android](#android) below, and for Macs, [macOS](#macos).

If your disc images are in another folder, choose it with **Choose folder** on the screen that says no discs
were found, or with **Options → Saves → Disc folder**. Weltall uses them where they are, without copying them.
Where no folder window can open (such as Steam's gaming mode), write the folder on the `discs.folder` line of
`Settings.txt` instead. [RecompLauncher](https://recomplauncher.com) can also install Weltall: pick your disc
images there and it fills in that line for you.

Players have run the Linux build on a Steam Deck and on CachyOS with an AMD graphics card.

Options covers display, sound, camera, text speed, auto-advancing text, bug fixes, controls, and a Modding
page with the balance options and the Assets page. **Auto-advance text** (Off by default) turns pages of
dialogue by itself after a pause to read them; choices always wait for you. During battles, R1 increases the speed from 1x to 2x to 4x, and
L1 decreases it. Press **L** (or a controller's L3, pressing the left stick) to read the dialogue so far in the
**message log**: Up and Down scroll it, L1 and R1 turn a page, and Cancel closes it. The game waits while it is open.
In the Equip screen's lists of weapons, accessories and Gear parts, L1 and R1 also move a page at a time.

If your controller's button labels differ from the prompts, choose **Options → Controls → Controller icons**.
**Automatic** follows the detected controller; **Xbox**, **PlayStation**, **Nintendo** and **Steam Deck** use
those symbols with your existing bindings. Nintendo uses B at the bottom, A at the right, Y at the left and X at the top.

To keep the original PlayStation button symbols in prompts and menus, turn on **Original PSX icons**
under **Options → Controls**. Your bindings still apply, and the rebinding rows show your actual keys.
**Button layout** moves the controller's buttons. With **Circle confirms**, ○ confirms and is the
3-point attack, and × cancels. **Japan** also swaps □ and △ as the Japanese release does: □ jumps and △ opens the
menu. Buttons you rebound yourself stay where you put them, and with Original PSX icons on, prompts show the
layout's symbols. In battle, the attack buttons are laid out as they sit on your controller.

To rearrange the party, open the menu and press Right from the command list. Select a character with
×, then select another to swap them. Press △ to restore the story's order. The first character leads
on the field and world map, and your order also applies in menus and ordinary battles.

Your order is saved for that group of characters. If someone joins or leaves during the story, the
party returns to the story's order; when the same group is together again, your order returns. In
Member Change, a replacement takes the outgoing character's position. Cutscenes, scripted battles,
and field scenes where party members are speaking or placed around the map use the story's order.

Later in the story, Citan and Emeralda each gain a second look. While rearranging the party, press □ on one of
them to switch between the two. Only the look changes: their sprites, attack animations and Deathblow names,
and Citan's Heimdal. Their stats, levels and damage stay the same. Like your party order, the choice is saved
with your game, and cutscenes and scripted battles show them as the story has them.

### After the ending

On the ending's last picture, wait a few seconds and press Confirm to make a **clear save**. It puts you
back before the final dungeon with your endgame progress and unlocks additional character options.

With a clear save available, **New Game** on the title screen offers **New Game+**. Pick the clear save
to start from, then choose whether to keep your money, equipment, items, Deathblows and levels. Story
items stay behind. **Limiter → Removed** keeps the ability to reach 7 AP. The other unlocked options
are explained in the game, or in the spoiler section below.

<details>
<summary>Postgame character and party options (story spoilers)</summary>

The clear save puts you aboard the Yggdrasil, with Elly available in Regurus. While arranging the party,
press □ on Fei to play as Id, with his own attacks and red Gears, or on Elly to give her purple hair.
These looks are available in New Game+ too.

New Game+'s **Elly → Returns** makes her available again at the member change in Merkava's core,
in Regurus. Her departure and the story's scenes still play as written; she is temporarily away with
Fei at Bethlehem.

</details>

### macOS

The Mac version runs on Macs with Apple silicon and macOS 14 or later; it draws with Metal. It is new: it has been
tested only on one Mac running macOS 27, with a keyboard and mouse, so other versions and controllers are unverified.

Open the downloaded disk image and drag `Weltall.app` to Applications, or wherever you like. The discs go in
`~/Library/Application Support/Weltall/Games` (Weltall makes the folder the first time it runs; in Finder, choose
**Go → Go to Folder**). Mods and Assets folders are beside it. Settings and saves are in the same
`Weltall` folder, which holds everything you'd copy to move the game to another Mac.

In a window the mouse pointer stays free: hold the right button and drag to turn the view. In full screen, moving the
mouse turns it, as on other computers.

The app is not signed by an Apple developer or notarized, so macOS blocks it the first time. On macOS 14, Control-click
`Weltall.app`, choose **Open**, then **Open** again. On macOS 15 and later, try to open it once, then choose **Open
Anyway** under **System Settings → Privacy & Security**. From a terminal, `xattr -dr com.apple.quarantine Weltall.app`
does the same.

### Android

The Android version runs on 64-bit phones and tablets with Android 10 or later and Vulkan graphics.
It isn't on Google Play and isn't registered with Google: it's only available as an APK from this
page, which you install yourself. Download it and open it on your device. If asked, allow your browser
or file manager to install apps. On Samsung devices, if Auto Blocker prevents installation, turn it off
under Settings → Security and privacy.

On Adreno 610 devices, MSAA falls back to single-sample rendering for Vulkan compatibility. You can
choose **Supersampling** under **Options → Display → Anti-aliasing** to smooth edges on those devices.

If Android blocks the APK because the developer is unverified, follow
[Android's setup instructions](https://developer.android.com/developer-verification/guides/faq).
You may need to enable apps from unverified developers in Developer options and wait 24 hours once.
You can also install it from a computer with `adb install`.

To give Weltall your discs, first put the disc images on the device in a folder inside Download, such
as `Download/Xenogears`: connect it to a computer by USB and copy them there. Then start Weltall, tap
**Add folder** and pick that folder: every disc image in it and in its subfolders is added. Android
doesn't let apps pick the Download folder itself, which is why they go in a folder of their own. You
can also tap **Add disc images** and pick the files: for a BIN/CUE disc, pick its `.cue` file together
with its `.bin` files. Weltall copies them into its own folder and starts once both discs are there. If you add only one, add
the other the same way, or tap **Continue anyway** to play with that one for now. You can delete the
copies in Download afterwards. To add more later, such as Disc 2 or the undub, use **Add disc images**
or **Add disc folder** under **Options → Saves**. Picking the same folder again only adds the disc
images that are new. If the game asks for a disc it doesn't have yet, such as Disc 2 at the end of
Disc 1, confirm and pick it right there.

While you play by touch, a PlayStation controller is drawn at the sides of the screen. A Bluetooth or
USB controller and a keyboard also work: the on-screen controller hides while you use one and comes
back when you touch the screen. Under **Options → Controls → Touch screen** you can swap its d-pad for
an analog stick, make it more see-through, and turn off its vibration.

Choose **Exit** at the bottom of the title menu to close Weltall and remove it from Android's recent
apps. You can also tap **Exit** on the disc setup or error screen. Press Home to leave the game in
recent apps and come back to it later.

Android keeps Weltall's own folder out of reach of computers and other apps, so **Options → Saves** has
a **This device** section. **Back up saves** writes all your saves into one zip file wherever you
choose, and **Restore saves** puts them back from one. A zip of a computer's `Saves` folder restores
the same way, so you can move a game from a computer to the phone. **Import saves** and **Export
card** pick and save their files with the same file picker. To update, install the new APK over the
old one. Your discs, saves, mods and settings stay where they are.

**Options → Modding** has a **This device** section as well. **Add zip file** and **Add folder** add
a texture pack, such as Perfect ART Works, or Perfect Works Build. Unpack a `.7z` or `.rar` file first,
then copy the folder to the device and pick it. Adding a texture pack turns on **External assets**, and
Perfect Works is turned on and used from the next time you start Weltall. Each mod and pack is listed
there with its size, and you can remove it. See [Docs/Modding.md](Docs/Modding.md#on-android).

### Default controls

| PlayStation | Keyboard | Gamepad |
|---|---|---|
| Directions | W A S D, arrow keys | D-pad, left stick |
| × | E, Enter | A |
| ○ | Q, Escape | B |
| □ | F | X |
| △ | Space | Y |
| L1, R1 | Tab, R | LB, RB |
| L2, R2 | 1, 4 | LT, RT |
| Start, Select | P, Backspace | Menu, View |
| Turn the view | Mouse | Right stick |
| Zoom | Mouse wheel | Right stick up and down |
| Reset the view | Middle mouse button | Right stick click |

On a PlayStation controller, A is ×, B is ○, X is □ and Y is △. On a Switch Pro Controller the buttons go by where
they sit, so B is ×, A is ○, Y is □ and X is △. You can rebind every control on the Controls page. Wherever the
game mentions a PlayStation button, it shows the key or controller button you've assigned to it.

Steam only gives a Steam Controller (or any controller Steam Input manages) its game layout in programs that Steam
starts. If you start Weltall another way, such as from RecompLauncher or a desktop shortcut, Steam keeps the
controller on its desktop layout, which makes it act as a mouse and keyboard, so Weltall doesn't see a controller. To
fix this, add `Weltall.exe` (`Weltall.sh` on Linux) to Steam with **Games → Add a Non-Steam Game to My Library** and
start it from there. It keeps the same settings and saves. Alternatively, change the controller's **Desktop Layout**
in Steam's controller settings to a gamepad layout, though that also changes how it works on your desktop.

### Saves and settings

On Windows, settings and saves are in `%LOCALAPPDATA%\Weltall`. On Linux, settings are in
`~/.config/Weltall`. Saves and quick save states are in `Saves` and `States` under `~/.local/share/Weltall`.
On a Mac, settings, saves and quick save states are all in `~/Library/Application Support/Weltall`.

To keep a self-contained Windows or Linux installation, create a `Portable` folder beside `Games`
while Weltall is closed. On the next launch, the game copies your existing settings, saves, and quick
save states into `Portable`, keeping any files already there. It uses that copy from then on. You can
archive the installation and extract it elsewhere with the same settings and saves.

Use the Saves page in Options to import a PlayStation memory-card image or an individual save file,
including emulator saves. You can also export a card as an `.mcr` image to `Saves\Cards`.

For a quick save while exploring on foot or in Gears, press **F5** to save a state and **F9** to load it.
**F6** and **F7** select the previous and next slot. There are ten slots; you can rebind these keys under
**Options → Controls → Save states**. States can be saved on the field or world map while you have
control, outside dialogue and cutscenes. In a vehicle, go inside the ship first. These states work only
in Weltall, and may not load in a different version. Keep ordinary saves too.

To assign a controller shortcut, select a binding slot and tap one button, or hold one and press
another on the same controller. Use a combo by pressing the buttons in that order. The first button
keeps its normal action. The second button runs the shortcut while the first is held.
The same two-button combos can be assigned and used with the on-screen controls. For example, hold
the on-screen Select button (−) and tap R1 to assign **Save state**, or tap L1 to assign **Load state**.

### Reporting a problem

If the game stops with an error on screen, attach the log file it names to a bug report and describe
what you were doing. If it crashes, zip and attach the newest crash folder:

- Windows: `%LOCALAPPDATA%\Weltall\Saved\Crashes`
- Linux: `~/.config/Epic/Weltall/Saved/Crashes`
- macOS: the newest `Weltall-*.ips` in `~/Library/Logs/DiagnosticReports`, and `~/Library/Logs/Weltall/Weltall.log`

That folder includes the log and crash dump. A save from just before the problem is helpful too. On
Android, tap **Save the log** on the error screen, or use **Save the log** under **Options → Saves**
after a crash, and attach the zip file it saves. It holds the logs of your last few sessions.
If Android returns directly to the launcher, reopen Weltall to export the logs. If you have ADB set up,
run `adb logcat -b crash -d` right after the crash to capture any native crash details.

## Development

The core (`Source/WeltallCore`) has no Unreal dependencies, so you can build and run its tests
separately. You'll need CMake 3.25+ and a C++20 compiler:

```sh
cd Tests
cmake --preset windows        # or: linux, linux-clang, macos
cmake --build --preset windows
ctest --preset windows
```

Tests that need game data look for disc images in `Games/` and report a skip if a disc is missing.
Oracle tests compare the port's results with stored digests from the original code, run in an
emulated CPU with inputs from the same generator used by the tests.

Story additions are plain text files in `Content/Story`, loaded at startup. Each folder is a pack
and each `.txt` file is a document. They can patch field scripts and messages, create maps from
existing map assets, change battle narration, add world map locations and define subchapter titles.
Scripts use the original game's instruction names and message markup. Each document references
the original content it needs and contains only the additions.

A Disc 2 expansion is a mod: a folder in `Mods` with its documents in a `disc2` folder and a
`mod.txt` naming it. The game ships two example scenes in `Content/Examples`: a battle lead-in and
a short dungeon. Both rejoin the original story
afterward. **Options → Modding → Extract example scenes** copies them into `Mods`, and from the next
start they play when you choose Extended as Disc 2 begins. **Export Disc 2** beside it writes
the second disc's maps and battle text into a new expansion folder. It changes nothing until you edit
one of its documents ([Docs/Modding.md](Docs/Modding.md#starting-from-export-disc-2)).
[Docs/Story](Docs/Story/README.md) explains how to write these documents using the examples.

`WeltallMapText` is built alongside the tests and prints a disc map in this text format, for example
`WeltallMapText 613`. Use it to inspect the scripts you're patching. Its output contains original game
scripts and text, so don't commit it. The tests check each document against its map or battle.

### Packaging

`Scripts/package.py` builds standalone packages from a commit. It needs an Unreal Engine 5.8 source
build, with `UE_ROOT` set in the environment or in a `local.env` file at the repository root:

```sh
python Scripts/package.py                     # Development
python Scripts/package.py DebugGame Shipping  # any of DebugGame, Development, Shipping
python Scripts/package.py --platform Linux    # for Linux, with the engine's toolchain in LINUX_MULTIARCH_ROOT
python Scripts/package.py --platform Android  # for Android
python Scripts/package.py --platform Mac      # for Mac, on a Mac
```

Packages are written to `out/builds/<Configuration>/<Platform>`. Run `Weltall.exe` or `Weltall.sh`
from there. The script links your checkout's disc images into the package's `Games` folder. Desktop
packages use the settings and saves described under [Saves and settings](#saves-and-settings).

A Mac package is built on a Mac with Xcode, and its `UE_ROOT` may be an installed engine or a source build, but
Shipping needs a source build (its target has a build environment of its own). The script checks the app by running
it for a while with its real renderer, so a window opens (leave the screen unlocked), and fails it if the game stops or leaves a crash report in
`~/Library/Logs/DiagnosticReports`. The app is signed ad hoc, with your home folder's path (and so your user name)
taken out of its executable. It reads its discs from `~/Library/Application
Support/Weltall/Games`, so no `Games` folder is linked beside it; the check is given your checkout's. Its release file
is a disk image holding `Weltall.app` and `Docs`, and the symbols archive holds the executable's `.dSYM`.

For Android auxiliary controller buttons, apply [the input patch](Scripts/UnrealAuxiliaryButtons.patch)
to the Unreal Engine 5.8.2 source tree with `git apply` before building.
An Android package needs the Android SDK in `ANDROID_HOME`, its NDK r27c in `NDKROOT` and a JDK 21
in `ANDROID_JAVA_HOME`. It holds two APKs: `Weltall-arm64.apk` for devices and `Weltall-x64.apk`,
which the script runs on the SDK's emulator as its check (the one running, or the virtual device
named in `ANDROID_AVD`), with the disc image in `ANDROID_CHECK_DISC` copied into the app's `Games`
folder. Both are signed with the key in the keystore `ANDROID_KEYSTORE` (its key named `weltall`,
the password in `ANDROID_KEYSTORE_PASSWORD`). Every later version has to be signed with the same
key, or Android won't install it as an update. A Shipping package needs the key; without one, the
other configurations use the SDK's debug key.

`python Scripts/package.py --archive Shipping` also creates a release zip in `out/releases`, without
disc images, and a separate debug symbols archive. For Android, the release file is the arm64 APK. Windows and
Linux packages carry a `recomplauncher.json` beside the program, which tells RecompLauncher how to set up and
start the game and where its saves and logs are.

`python Scripts/release.py 1.0.5` builds the Windows, Linux and Android Shipping packages from a
pushed commit whose `ProjectVersion` matches that version. It creates the archives and a GitHub draft
release with the player downloads and release notes, using the GitHub CLI. Publish the draft from
the release page. A Mac package is added to that draft from a Mac, with the same commit checked out:
`python Scripts/release.py 1.0.4 --platforms Mac --attach`.

## Credits

Four of Weltall's bug fixes follow fixes first made in the fan mod
[Perfect Works Build](https://github.com/PWBuild-Team/Perfect_Works_Build). When you use your own copy of the mod,
Weltall also recreates the mod's changes to the game's code: the battle dialogue windows, the rebalanced party and
items, and the Battling arena modes.

Weltall is not affiliated with or endorsed by the Perfect Works Build team. Like a texture pack, the mod is something
you add from your own copy, so please report problems you have with it in Weltall on Weltall's issues page, not to
the mod's team.

## License

Weltall's code is under the MIT License; see `LICENSE`. Third-party code keeps its own license, listed
in `ThirdPartyNotices.md`. This license applies only to Weltall, not to *Xenogears* or its game content
and trademarks.

## Support

If you'd like to help support Weltall or my future ports, you can do so through
[GitHub Sponsors](https://github.com/sponsors/Roman215) or [Ko-fi](https://ko-fi.com/roman215).
