"""Builds a release of the game and drafts it on GitHub.

    python Scripts/release.py 0.8.0                      # the three Shipping packages, their files, a draft release
    python Scripts/release.py 0.8.0 --archives-only      # the files alone, to look at before drafting
    python Scripts/release.py 0.8.0 --platforms Windows  # one platform
    python Scripts/release.py 0.8.0 --platforms Mac --attach  # on a Mac: add the Mac package to the draft made elsewhere

The release is built from HEAD, which must be clean, already pushed to GitHub (the draft points at it) and carry the
version in Config/DefaultGame.ini's ProjectVersion. Each platform's Shipping package is built, run and archived by
package.py; its files are then named by the version, the system and the processor in out/releases:
Weltall-<version>-Windows-x64.zip and Weltall-<version>-Linux-x64.zip for players (Android's is the APK itself,
Weltall-<version>-Android.apk, signed with the project's key; Mac's is a disk image, Weltall-<version>-Mac-arm64.dmg),
each with ...-symbols.zip beside it, which stays with
whoever builds releases (it turns a player's crash report into source lines). Launchers that install releases from
GitHub pick a player's file by those words. The notes go beside them as Weltall-<version>-notes.md.

Without --archives-only a draft release is made with the GitHub CLI (gh, logged in), the players' files attached and
the notes as its text, and the commit is tagged v<version> here. Nothing is published: the draft waits on the
release page to be read, edited and published by hand, which creates the tag on GitHub. GitHub attaches the tag's
source code to the release by itself.

A Mac package can only be built on a Mac, so it joins a draft after the draft is made: --attach builds from the same
commit the draft points at, uploads the players' files to it and, for Mac, adds a macOS section to its notes, leaving
the rest of the notes as they are. It makes no draft and no tag.
"""

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
RELEASES = REPO / "out" / "releases"
PLATFORMS = ["Windows", "Linux", "Android"]
# A Mac package is built on a Mac, so it is not among the default platforms and joins a draft with --attach.
CHOICES = [*PLATFORMS, "Mac"]
# What players download for each platform: a zip of the package, but Android's APK, which installs as it is, and Mac's
# disk image.
PLAYERS_FILE = {"Android": ".apk", "Mac": ".dmg"}
# Each platform's name in the release's files: its system and processor, as launchers pick a player's file by them.
RELEASE_NAME = {"Windows": "Windows-x64", "Linux": "Linux-x64", "Android": "Android", "Mac": "Mac-arm64"}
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


MAC_HEADING = "## macOS"
MAC_NOTES = """\
## macOS

On a Mac with Apple silicon (macOS 14 or later), open the Mac download, drag `Weltall.app` to Applications and put
the disc images in `~/Library/Application Support/Weltall/Games`; the game makes that folder the first time it runs.
The app isn't signed by an Apple developer or notarized, so macOS blocks it the first time. On macOS 14,
Control-click `Weltall.app`, choose **Open**, then **Open** again. On macOS 15 and later, try to open it once, then
choose **Open Anyway** under **System Settings → Privacy & Security**. Settings, saves, Mods and Assets are in
`~/Library/Application Support/Weltall`. The [README](https://github.com/Roman215/Weltall#macos) explains how.

The Mac version is new and has had little testing: one Apple silicon Mac running macOS 27, with a keyboard and mouse.
If you run into problems on a Mac, please report them with your Mac's model and macOS version. For a crash, attach
the newest `Weltall-*.ips` file in `~/Library/Logs/DiagnosticReports` and `~/Library/Logs/Weltall/Weltall.log`.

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


def with_mac_notes(notes):
    """The notes with the macOS section before their Support section (at the end without one); as they are if they
    already have it."""
    notes = notes.replace("\r\n", "\n")
    if MAC_HEADING in notes.splitlines():
        return notes
    section = unwrapped(MAC_NOTES)
    before, support, after = notes.partition("## Support")
    if support:
        return before + section + support + after
    return notes.rstrip("\n") + "\n\n" + section


def git(*arguments):
    return subprocess.run(["git", "-C", str(REPO), *arguments], capture_output=True, text=True, check=True).stdout.strip()


def refuse(message):
    sys.exit(f"release: {message}")


def check_source(version, attaching):
    """Refuses unless HEAD is clean, carries the version and, when a release is to be made, has no release tag yet."""
    if git("status", "--porcelain"):
        refuse("the working tree has changes: commit them first")
    ini = (REPO / "Config" / "DefaultGame.ini").read_text(encoding="utf-8")
    found = PROJECT_VERSION.search(ini)
    if found is None or found.group(1).strip() != version:
        refuse(f"Config/DefaultGame.ini's ProjectVersion is {found.group(1).strip() if found else 'missing'}, not {version}")
    if not attaching and subprocess.run(["git", "-C", str(REPO), "rev-parse", "-q", "--verify", f"refs/tags/v{version}"],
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


def find_draft(version, commit):
    """The notes of the draft release of version, refusing unless there is one and it points at commit."""
    found = subprocess.run(["gh", "release", "view", f"v{version}", "--json", "isDraft,targetCommitish,body"], cwd=REPO,
                           capture_output=True, text=True, encoding="utf-8")
    if found.returncode != 0:
        refuse(f"there is no v{version} release to attach to: {found.stderr.strip()}")
    release = json.loads(found.stdout)
    if not release["isDraft"]:
        refuse(f"v{version} is published already: only a draft is added to")
    if release["targetCommitish"] != commit:
        refuse(f"the v{version} draft points at {release['targetCommitish']}, not at HEAD ({commit[:7]}): check that commit out")
    return release["body"]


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
    parser.add_argument("--platforms", nargs="+", default=PLATFORMS, choices=CHOICES, help="the platforms to release (default: Windows, Linux and Android)")
    parser.add_argument("--archives-only", action="store_true", help="write the players' files and the notes, but tag and draft nothing")
    parser.add_argument("--attach", action="store_true", help="add the platforms' files to the version's existing draft release")
    args = parser.parse_args()
    if not VERSION.fullmatch(args.version):
        parser.error(f"a version is three numbers, as 0.8.0: not {args.version}")

    if args.attach and args.archives_only:
        parser.error("--attach uploads to a draft and --archives-only uploads nothing: choose one")
    if "Mac" in args.platforms and not (args.attach or args.archives_only):
        parser.error("a Mac package joins a draft made elsewhere: use --attach (or --archives-only)")

    check_source(args.version, args.attach)
    commit = git("rev-parse", "HEAD")
    if not args.archives_only:
        check_pushed(commit)
    # Looked for before the long builds, and read again after them: the draft may be edited meanwhile.
    if args.attach:
        find_draft(args.version, commit)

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
    if args.attach:
        text = find_draft(args.version, commit)
    else:
        text = unwrapped(NOTES.format(version=args.version))
    notes.write_text(with_mac_notes(text) if "Mac" in args.platforms else text, encoding="utf-8")
    print(f"release: {notes.relative_to(REPO)}")
    if args.archives_only:
        return 0

    if args.attach:
        uploaded = subprocess.run(["gh", "release", "upload", f"v{args.version}", *map(str, players)], cwd=REPO)
        if uploaded.returncode != 0:
            refuse(f"gh could not upload to the draft (exit status {uploaded.returncode})")
        if "Mac" in args.platforms:
            edited = subprocess.run(["gh", "release", "edit", f"v{args.version}", "--notes-file", str(notes)], cwd=REPO)
            if edited.returncode != 0:
                refuse(f"the files are uploaded, but gh could not edit the draft's notes: add them from {notes}")
        print(f"release: added to the v{args.version} draft: read it on the release page")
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
