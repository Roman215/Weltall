"""Builds a release of the game and drafts it on GitHub.

    python Scripts/release.py 0.8.0                      # the three Shipping packages, their files, a draft release
    python Scripts/release.py 0.8.0 --archives-only      # the files alone, to look at before drafting
    python Scripts/release.py 0.8.0 --platforms Windows  # one platform

The release is built from HEAD, which must be clean, already pushed to GitHub (the draft points at it) and carry the
version in Config/DefaultGame.ini's ProjectVersion. Each platform's Shipping package is built, run and archived by
package.py; its files are then named by the version, the system and the processor in out/releases:
Weltall-<version>-Windows-x64.zip and Weltall-<version>-Linux-x64.zip for players (Android's is the APK itself,
Weltall-<version>-Android.apk, signed with the project's key), each with ...-symbols.zip beside it, which stays with
whoever builds releases (it turns a player's crash report into source lines). Launchers that install releases from
GitHub pick a player's file by those words. The notes go beside them as Weltall-<version>-notes.md.

Without --archives-only a draft release is made with the GitHub CLI (gh, logged in), the players' files attached and
the notes as its text, and the commit is tagged v<version> here. Nothing is published: the draft waits on the
release page to be read, edited and published by hand, which creates the tag on GitHub. GitHub attaches the tag's
source code to the release by itself.
"""

import argparse
import re
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
RELEASES = REPO / "out" / "releases"
PLATFORMS = ["Windows", "Linux", "Android"]
# What players download for each platform: a zip of the package, but Android's APK, which installs as it is.
PLAYERS_FILE = {"Android": ".apk"}
# Each platform's name in the release's files: its system and processor, as launchers pick a player's file by them.
RELEASE_NAME = {"Windows": "Windows-x64", "Linux": "Linux-x64", "Android": "Android"}
VERSION = re.compile(r"\d+\.\d+\.\d+")
PROJECT_VERSION = re.compile(r"^ProjectVersion=(.*)$", re.MULTILINE)

NOTES = """\
Weltall {version} is a native port of *Xenogears* (PlayStation, 1998), rebuilt in Unreal Engine 5.
You'll need your own copy of the USA release or a supported English undub. No game data is included.

## What's new

### Setup and menus

- Choose a folder containing your discs on Windows or Linux, without copying them into `Games`.
  Use **Choose folder** on the missing-disc screen or **Options → Saves → Disc folder**.
- Add RecompLauncher support, including disc selection, settings and save locations. Desktop downloads
  now name their system and processor: `Windows-x64` and `Linux-x64`.
  [Issue #66](https://github.com/Roman215/Weltall/issues/66)
- Choose the save/load animation's duration in **Options → Display**: Off, Original, or 1, 2 or 3 seconds.
  Original uses the console's timing. Off remains the default.
  [Issue #63](https://github.com/Roman215/Weltall/issues/63)
- Use L1/R1 to move a page at a time through the Equip screen's weapon, accessory and Gear-part lists.
  [Issue #58](https://github.com/Roman215/Weltall/issues/58)

### Balance options

- Reduce experience and gold to None, 1/4, 1/2 or 3/4 of normal, alongside the existing higher rates.
- Turn **Deathblow levels** off to learn Deathblows through practice before their normal level
  requirements. Story requirements still apply.
- Choose **Battle rules** (Original or Rebalanced) and **Arena rules** (Original, Basic or Expert)
  directly from the Balance page. These choose the rules; rebalanced enemy, item and Gear data still
  comes from your discs or mods. Both settings default to Original.

### Fixes

- Add **Original field camera** to use the game's angles and distance. Free camera framing also keeps
  your chosen turn during ordinary dialogue, including Yui's kitchen conversation, while staged
  cutscenes can still use the game's view. [Issue #62](https://github.com/Roman215/Weltall/issues/62)
- Draw complete battle dialogue windows on prepatched Perfect Works Build discs, including the first
  battle in Lahan. [Issue #64](https://github.com/Roman215/Weltall/issues/64)
- Allow Billy's partially used ammunition to be reloaded with the same type. Full loads use no spare
  ammunition, and the Equip screen shows the remaining shots.
  [Issue #65](https://github.com/Roman215/Weltall/issues/65)
- Avoid the failing field MSAA pipeline on Android's Adreno 650 graphics hardware. This addresses the
  startup failure in the Galaxy Note 20 Ultra log; confirmation on the affected phone is still needed.
  [Issue #70](https://github.com/Roman215/Weltall/issues/70)
- Request the display's highest supported refresh rate on Android, including after returning to the app.
  [Issue #68](https://github.com/Roman215/Weltall/issues/68)

### Mod compatibility

Perfect Works Build 0.11.4 is the tested version. The changed rebalance and battle dialogue code
in 0.12.x is not supported; those parts keep the original game's behavior, and the log explains
which files were left out.

The [modding guide](https://github.com/Roman215/Weltall/blob/main/Docs/Modding.md#digits-in-place-of-punctuation)
now explains how to recover punctuation that appears as digits when another font replaces the script's font.
[Issue #74](https://github.com/Roman215/Weltall/issues/74)

## Playing

1. Download the Windows or Linux zip below and unzip it wherever you want.
2. Put both disc images in the `Games` folder, or use **Choose folder** when Weltall starts to select
   the folder containing them. BIN/CUE, raw IMG and CHD made from raw images preserve movie audio.
   Movies are silent with 2048-byte data-only images.
3. Run `Weltall.exe` on Windows 10 or 11 (64-bit, DirectX 12), or `Weltall.sh` on Linux (64-bit, Vulkan).

On Android 10 or later (64-bit, Vulkan), install the APK instead. Copy the disc images from a computer
by USB into a folder inside the device's Download folder, such as `Download/Xenogears` (Android doesn't
let apps pick Download itself), then start Weltall, tap **Add folder** and pick that folder. Weltall
isn't on Google Play or registered with Google. When you open the APK, your phone may ask you to allow
your browser or file manager to install apps. The
[README](https://github.com/Roman215/Weltall#android) explains how.

On Windows, settings and saves are in `%LOCALAPPDATA%\\Weltall`. On Linux, settings are in
`~/.config/Weltall` and saves are in `~/.local/share/Weltall/Saves`. On Android, the Saves page in
Options backs them up to a file and restores them. You can import PlayStation memory-card saves from the
Saves page in Options. See the
[README](https://github.com/Roman215/Weltall#playing) for controls and more details.

For a portable Windows or Linux installation, create a `Portable` folder beside `Games` before
starting the game. Weltall copies your existing settings and saves there on the first launch and uses
that folder from then on.

## What to expect

Both discs are playable, and gameplay behavior has been checked against the original game's code.
I've finished my own playthrough, including the ending and a clear save. Automated tests have run
every map and story battle, along with long stretches of the story from save to save. You can play
from start to finish, and I'm fixing reported issues as they come in.

Players have run the Linux build on a Steam Deck and on CachyOS with an AMD graphics card. If you run
into problems on Linux, please report them.

I've played the Android version on my own phone, and it's also been checked on Android's emulator.
If you run into problems on Android, please report them with your phone or tablet's model.

If the game stops with an error on screen, attach the log file it names to a
[bug report](https://github.com/Roman215/Weltall/issues/new?template=bug_report.md) and describe what you
were doing. If it crashes, zip and attach the newest folder in `%LOCALAPPDATA%\\Weltall\\Saved\\Crashes`
(Windows) or `~/.config/Epic/Weltall/Saved/Crashes` (Linux). On Android, tap **Save the log** on the
error screen or reopen the game and use **Options → Saves → Save the log**. Attach the zip file it
saves. A save from just before the problem helps too.

## Support

If you'd like to help support Weltall or my future ports, you can do so through
[GitHub Sponsors](https://github.com/sponsors/Roman215) or [Ko-fi](https://ko-fi.com/roman215).
"""


def unwrapped(text):
    """Text with each paragraph and list item on one line: GitHub shows a release's notes with every line break kept."""
    lines = []
    for line in text.splitlines():
        joins = lines and lines[-1].strip() and line.strip() and not line.startswith("#") and not lines[-1].startswith("#")
        if joins and not re.match(r"(\d+\.|[-*]) ", line):
            lines[-1] += " " + line.strip()
        else:
            lines.append(line)
    return "\n".join(lines) + "\n"


def git(*arguments):
    return subprocess.run(["git", "-C", str(REPO), *arguments], capture_output=True, text=True, check=True).stdout.strip()


def refuse(message):
    sys.exit(f"release: {message}")


def check_source(version):
    """Refuses unless HEAD is clean, carries the version and has no release tag yet."""
    if git("status", "--porcelain"):
        refuse("the working tree has changes: commit them first")
    ini = (REPO / "Config" / "DefaultGame.ini").read_text(encoding="utf-8")
    found = PROJECT_VERSION.search(ini)
    if found is None or found.group(1).strip() != version:
        refuse(f"Config/DefaultGame.ini's ProjectVersion is {found.group(1).strip() if found else 'missing'}, not {version}")
    if subprocess.run(["git", "-C", str(REPO), "rev-parse", "-q", "--verify", f"refs/tags/v{version}"],
                      capture_output=True).returncode == 0:
        refuse(f"v{version} is tagged already")


def check_pushed(commit):
    """Refuses unless gh is logged in and GitHub has the commit the draft will point at."""
    try:
        found = subprocess.run(["gh", "api", f"repos/{{owner}}/{{repo}}/commits/{commit}", "--silent"], cwd=REPO,
                               capture_output=True, text=True)
    except FileNotFoundError:
        refuse("the GitHub CLI (gh) is not installed")
    if found.returncode != 0:
        refuse(f"GitHub does not have {commit[:7]} (push it first; is gh logged in?): {found.stderr.strip()}")


def build(platform, commit):
    """The platform's Shipping package of commit built, run and archived by package.py; the archives' paths."""
    print(f"release: building the Shipping package for {platform}")
    status = subprocess.run([sys.executable, str(REPO / "Scripts" / "package.py"), "Shipping", "--archive",
                             "--platform", platform, "--revision", commit]).returncode
    if status != 0:
        refuse(f"the {platform} package failed (exit status {status}): see package.py's output above")
    revision = (REPO / "out" / "builds" / "Shipping" / platform / "Revision.txt").read_text(encoding="utf-8").strip()
    if revision != git("rev-parse", "--short", commit):
        refuse(f"the {platform} package is of {revision}, not of {commit[:7]}")
    return RELEASES / f"Weltall-{revision}-{platform}{players_file(platform)}", RELEASES / f"Weltall-{revision}-{platform}-symbols.zip"


def players_file(platform):
    return PLAYERS_FILE.get(platform, ".zip")


def main():
    sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("version", help="the release's version, as ProjectVersion has it (0.8.0)")
    parser.add_argument("--platforms", nargs="+", default=PLATFORMS, choices=PLATFORMS, help="the platforms to release (default: all three)")
    parser.add_argument("--archives-only", action="store_true", help="write the players' files and the notes, but tag and draft nothing")
    args = parser.parse_args()
    if not VERSION.fullmatch(args.version):
        parser.error(f"a version is three numbers, as 0.8.0: not {args.version}")

    check_source(args.version)
    commit = git("rev-parse", "HEAD")
    if not args.archives_only:
        check_pushed(commit)

    players = []
    for platform in args.platforms:
        archive, symbols = build(platform, commit)
        named = RELEASES / f"Weltall-{args.version}-{RELEASE_NAME[platform]}{players_file(platform)}"
        archive.replace(named)
        if symbols.is_file():
            symbols.replace(RELEASES / f"Weltall-{args.version}-{RELEASE_NAME[platform]}-symbols.zip")
        players.append(named)
        print(f"release: {named.relative_to(REPO)}")
    notes = RELEASES / f"Weltall-{args.version}-notes.md"
    notes.write_text(unwrapped(NOTES.format(version=args.version)), encoding="utf-8")
    print(f"release: {notes.relative_to(REPO)}")
    if args.archives_only:
        return 0

    drafted = subprocess.run(["gh", "release", "create", f"v{args.version}", *map(str, players), "--draft", "--target", commit,
                              "--title", f"Weltall {args.version}", "--notes-file", str(notes)], cwd=REPO)
    if drafted.returncode != 0:
        refuse(f"gh could not make the draft (exit status {drafted.returncode})")
    git("tag", f"v{args.version}", commit)
    print(f"release: drafted v{args.version}: read it on the release page, then publish it there")
    return 0


if __name__ == "__main__":
    sys.exit(main())
