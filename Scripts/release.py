"""Builds a release of the game and drafts it on GitHub.

    python Scripts/release.py 0.8.0                      # every platform's package, their files, a draft release
    python Scripts/release.py 0.8.0 --archives-only      # the files alone, to look at before drafting
    python Scripts/release.py 0.8.0 --platforms Windows  # one platform

The release is built from HEAD, which must be clean, already pushed to GitHub (the draft points at it) and carry the
version in Config/DefaultGame.ini's ProjectVersion. Each platform's Shipping package is built, run and archived by
package.py; its files are then named by the version, the system and the processor in out/releases:
Weltall-<version>-Windows-x64.zip and Weltall-<version>-Linux-x64.zip for players (Android's is the APK itself,
Weltall-<version>-Android.apk, signed with the project's key), each with ...-symbols.zip beside it, which stays with
whoever builds releases (it turns a player's crash report into source lines). Launchers that install releases from
GitHub pick a player's file by those words. The notes go beside them as Weltall-<version>-notes.md.

The SDL version's files, Weltall-<version>-Windows-SDL.zip and Weltall-<version>-Linux-SDL.zip, are package_sdl.py's. Their
names leave out the processor, so that a launcher takes the other version's file first. Weltall-<version>-macOS-SDL.zip is
the app GitHub's Macs built from the same commit: start that with "gh workflow run apple.yml" once the commit is pushed, and
run this when it has finished.

Without --archives-only a draft release is made with the GitHub CLI (gh, logged in), the players' files attached and
the notes as its text, and the commit is tagged v<version> here. Nothing is published: the draft waits on the
release page to be read, edited and published by hand, which creates the tag on GitHub. GitHub attaches the tag's
source code to the release by itself.
"""

import argparse
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
RELEASES = REPO / "out" / "releases"
PLATFORMS = ["Windows", "Linux", "Android", "Windows-SDL", "Linux-SDL", "macOS-SDL"]
# What players download for each platform: a zip of the package, but Android's APK, which installs as it is.
PLAYERS_FILE = {"Android": ".apk"}
# Each platform's name in the release's files: its system and processor, as launchers pick a player's file by them.
RELEASE_NAME = {"Windows": "Windows-x64", "Linux": "Linux-x64"}
# The workflow that builds the macOS app, what it uploads, and the app's file in that.
APPLE_WORKFLOW = "apple.yml"
APPLE_ARTIFACT = "weltall-sdl-apple"
MACOS_FILE = "WeltallSdl-macOS.zip"
VERSION = re.compile(r"\d+\.\d+\.\d+")
PROJECT_VERSION = re.compile(r"^ProjectVersion=(.*)$", re.MULTILINE)

NOTES = """\
Weltall {version} is a native port of *Xenogears* (PlayStation, 1998), rebuilt in Unreal Engine 5. You need your own copy
of the game: the USA version, the original Japanese version or a supported English undub. No game data is included.

## What's new

### RetroAchievements

- You can now unlock the game's achievements on [RetroAchievements](https://retroachievements.org) as you play. Sign in
  under **Options → RetroAchievements**, where you can also see the whole list. Unlocks count as casual (softcore).
  [Issue #81](https://github.com/Roman215/Weltall/issues/81)

### Languages

- The Russian translation by RGR and Timber Maniacs now works. Weltall's own menus are in Russian with it too.
  [Issue #85](https://github.com/Roman215/Weltall/issues/85)
- Fixed **Button layout** with the Japanese version: choosing **Japan** swapped the buttons back to the USA layout. On a
  keyboard, Enter now confirms and Escape cancels there too. If you changed the face buttons yourself for the Japanese
  version, check them once under **Options → Controls**. [Issue #90](https://github.com/Roman215/Weltall/issues/90)

### Mods

- Discs patched with HexBreaker's System ID mod now work. You can also turn its transformations on for any discs with
  **Options → Modding → System ID**. [Issue #88](https://github.com/Roman215/Weltall/issues/88)
- On Android, large texture packs like Xenogears HD are no longer unpacked. Weltall reads the zip file where you keep it, so
  the pack doesn't take up any extra space. [Issue #79](https://github.com/Roman215/Weltall/issues/79)
- Fixed Perfect Works Build showing numbers instead of some punctuation when `Assets/text` also has an unedited copy of the
  game's font. [Issue #74](https://github.com/Roman215/Weltall/issues/74)

### Settings and saves

- Your settings and saves now live in a `Romasters` folder that my other ports will share, for example
  `%LOCALAPPDATA%\\Romasters\\Weltall` on Windows. Weltall moves them there the first time it starts. If you go back to
  an older version, move the `Weltall` folder back out of `Romasters`.
- If you use a `Portable` folder, logs and crash reports now go there too. If copying your saves into it failed partway, older
  saves could come back the next time you started. That's fixed.

## Playing

1. Download the zip for your system below and unzip it wherever you like. To update, unzip it into the folder you
   already have and replace the files.
2. Put your disc images in the `Games` folder, or press **Choose folder** when Weltall starts. Use BIN/CUE or CHD if you
   can: most ISO files have no sound in the movies.
3. Run `Weltall.exe` on Windows 10 or 11 (64-bit, DirectX 12 or 11), or `Weltall.sh` on Linux (64-bit, Vulkan).
   On Windows 7, use the `Windows-SDL` zip and run `WeltallSdl.exe`.

On a Mac, download the `macOS-SDL` zip. macOS blocks the app the first time: try to open it, then click **Open Anyway** under
**System Settings → Privacy & Security**.

For phones and tablets with Android 10 or later, download the APK. The
[README](https://github.com/Roman215/Weltall#android) explains how to install it and add your discs. It also covers
controls, saves and everything else.

## What to expect

The game is playable from start to finish on both discs. I've played it through to the end, automated tests cover every
map and story battle, and I fix problems as people report them.

If something goes wrong, please open a
[bug report](https://github.com/Roman215/Weltall/issues/new?template=bug_report.md) or post in `#weltall-feedback` on
[Discord](https://discord.gg/R33dND9Wxs). The README explains
[which files to attach](https://github.com/Roman215/Weltall#reporting-a-problem). The Discord server also has news and
builds to test before they're released.

## Support

If you'd like to support Weltall or my future ports, you can do so through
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
    """The platform's package of commit built, run and archived by its script; the archives' paths."""
    if platform == "macOS-SDL":
        return macos_app(commit)
    print(f"release: building the package for {platform}")
    system, _, sdl = platform.partition("-")
    script = ["package_sdl.py"] if sdl else ["package.py", "Shipping"]
    status = subprocess.run([sys.executable, str(REPO / "Scripts" / script[0]), *script[1:], "--archive",
                             "--platform", system, "--revision", commit]).returncode
    if status != 0:
        refuse(f"the {platform} package failed (exit status {status}): see {script[0]}'s output above")
    folder = REPO / "out" / "builds" / ("Sdl" if sdl else "Shipping") / system
    revision = (folder / "Revision.txt").read_text(encoding="utf-8").strip()
    if revision != git("rev-parse", "--short", commit):
        refuse(f"the {platform} package is of {revision}, not of {commit[:7]}")
    name = f"Weltall-{revision}-SDL-{system}" if sdl else f"Weltall-{revision}-{system}"
    return RELEASES / f"{name}{players_file(platform)}", RELEASES / f"{name}-symbols.zip"


def macos_app(commit):
    """The macOS app GitHub built from commit, fetched into RELEASES; its path, and one for the symbols it has none of."""
    runs = json.loads(subprocess.run(["gh", "run", "list", "--workflow", APPLE_WORKFLOW, "--commit", commit, "--status", "success",
                                      "--json", "databaseId"], cwd=REPO, capture_output=True, text=True, check=True).stdout)
    if not runs:
        refuse(f"GitHub has built no macOS app of {commit[:7]}: run it with \"gh workflow run {APPLE_WORKFLOW}\" and wait for its end")
    RELEASES.mkdir(parents=True, exist_ok=True)
    fetched = RELEASES / f"Weltall-{commit[:7]}-SDL-macOS.zip"
    with tempfile.TemporaryDirectory(dir=RELEASES) as folder:
        subprocess.run(["gh", "run", "download", str(runs[0]["databaseId"]), "--name", APPLE_ARTIFACT, "--dir", folder], cwd=REPO, check=True)
        (Path(folder) / MACOS_FILE).replace(fetched)
    return fetched, fetched.with_name(f"{fetched.stem}-symbols.zip")


def release_name(platform):
    return RELEASE_NAME.get(platform, platform)


def players_file(platform):
    return PLAYERS_FILE.get(platform, ".zip")


def main():
    sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("version", help="the release's version, as ProjectVersion has it (0.8.0)")
    parser.add_argument("--platforms", nargs="+", default=PLATFORMS, choices=PLATFORMS, help="the platforms to release (default: all)")
    parser.add_argument("--archives-only", action="store_true", help="write the players' files and the notes, but tag and draft nothing")
    args = parser.parse_args()
    if not VERSION.fullmatch(args.version):
        parser.error(f"a version is three numbers, as 0.8.0: not {args.version}")

    check_source(args.version)
    commit = git("rev-parse", "HEAD")
    if not args.archives_only or "macOS-SDL" in args.platforms:
        check_pushed(commit)

    players = []
    for platform in args.platforms:
        archive, symbols = build(platform, commit)
        named = RELEASES / f"Weltall-{args.version}-{release_name(platform)}{players_file(platform)}"
        archive.replace(named)
        if symbols.is_file():
            symbols.replace(RELEASES / f"Weltall-{args.version}-{release_name(platform)}-symbols.zip")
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
