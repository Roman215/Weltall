"""Builds a standalone package of the game's SDL version for Windows or Linux.

    python Scripts/package_sdl.py                         # for Windows
    python Scripts/package_sdl.py --platform Linux        # for Linux
    python Scripts/package_sdl.py --revision my-branch    # another commit than HEAD
    python Scripts/package_sdl.py --check-only            # start the existing package and read its log
    python Scripts/package_sdl.py --archive               # also write the package as a zip archive for a release

As package.py does for the Unreal version, it exports a committed revision, into out/package/WeltallSdl, builds it there and
puts the result in out/builds/Sdl/<Platform>, the checkout's discs hard-linked beside it. The build's full log is
out/builds/Sdl-<Platform>.log. Each new package is then run for some seconds, unseen and unheard, with a profile of its own,
and its log read.

With --archive, a package that built and ran is also written to out/releases as Weltall-<revision>-SDL-<Platform>.zip, without
the discs, and its symbols beside it as ...-symbols.zip, which stays with whoever builds releases.

A Windows package needs CMAKE and VULKAN_SDK, from the environment or local.env. A Linux one is built and run in WSL_DISTRO,
against the Steam Runtime's SDK, so that it runs on the systems players have: Source/WeltallSdl/Linux/steam-runtime.sh fetches
that, and STEAM_RUNTIME_SDK names its folder there; VULKAN_SDK_LINUX names the Vulkan SDK's folder there.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import package
import recomplauncher

PROJECT = package.REPO / "out" / "package" / "WeltallSdl"
BUILDS = package.BUILDS / "Sdl"
SOURCE = "Source/WeltallSdl"
PROJECT_PATHS = ["Source/WeltallCore", "Source/ThirdParty", SOURCE, "Shaders", "Content/Story", "Content/Examples", "Config/DefaultGame.ini",
                 "ThirdParty/Catch2", "Docs"]
PRESETS = {"Windows": "windows", "Linux": "linux-release"}
PROGRAMS = {"Windows": "WeltallSdl.exe", "Linux": "WeltallSdl"}
# What the build puts beside the program for it.
CONTENT = ["Story", "Examples"]
NOTICES = "NOTICES.txt"
# The C library of the oldest systems a Linux package is meant for.
GLIBC = (2, 31)
# The game's window and sound where nobody attends: drawn and played, seen and heard by none.
UNATTENDED = {"SDL_VIDEODRIVER": "offscreen", "SDL_AUDIODRIVER": "dummy"}


def built_folder(platform):
    folder = PROJECT / "out" / "sdl" / PRESETS[platform]
    return folder / "Release" if platform == "Windows" else folder


def in_wsl(script, **settings):
    """A command that runs script in the WSL distribution, settings in its environment."""
    environment = [f"{name}={value}" for name, value in settings.items()]
    return ["wsl", "-d", package.setting("WSL_DISTRO"), "--exec", "env", *environment, "bash", "-e", package.wsl_path(script)]


def build_commands(platform, scratch):
    if platform == "Windows":
        os.environ["VULKAN_SDK"] = package.setting("VULKAN_SDK")
        # Visual Studio's compiler, on as many files at once as there are processors.
        os.environ["CL"] = "/MP"
        cmake = package.setting("CMAKE")
        return [[cmake, "--preset", PRESETS[platform]], [cmake, "--build", "--preset", PRESETS[platform], "--target", "WeltallSdl", "--parallel"]]
    script = scratch / "build.sh"
    script.write_text(f'. "$VULKAN_SDK_LINUX/setup-env.sh"\ncmake --preset {PRESETS[platform]}\n'
                      f"cmake --build --preset {PRESETS[platform]} --target WeltallSdl\n"
                      f'cd "{package.wsl_path(built_folder(platform))}"\n'
                      "objcopy --only-keep-debug WeltallSdl WeltallSdl.debug\n", encoding="utf-8", newline="\n")
    return [in_wsl(script, STEAM_RUNTIME_SDK=package.setting("STEAM_RUNTIME_SDK"), VULKAN_SDK_LINUX=package.setting("VULKAN_SDK_LINUX"))]


def build(platform, revision):
    """Compiles the export and replaces the previous package, only once all succeeded."""
    log_path = package.BUILDS / f"Sdl-{platform}.log"
    print(f"Building for {platform} (log: {log_path.relative_to(package.REPO)})")
    with tempfile.TemporaryDirectory() as scratch, open(log_path, "wb") as log:
        for command in build_commands(platform, Path(scratch)):
            status = subprocess.run(command, cwd=PROJECT / SOURCE, stdout=log, stderr=subprocess.STDOUT, creationflags=package.CREATE_NO_WINDOW).returncode
            if status:
                print(f"FAILED with exit status {status}")
                return False
    built = built_folder(platform)
    folder = BUILDS / platform
    folder.mkdir(parents=True, exist_ok=True)
    for name in CONTENT:
        shutil.rmtree(folder / name, ignore_errors=True)
        shutil.copytree(built / name, folder / name)
    shutil.rmtree(folder / "Docs", ignore_errors=True)
    shutil.copytree(PROJECT / "Docs", folder / "Docs")
    try:
        for name in [PROGRAMS[platform], NOTICES]:
            shutil.copyfile(built / name, folder / name)
    except PermissionError:
        print(f"{folder.relative_to(package.REPO)} is in use (is the game running?): close the game and run this again")
        return False
    if platform == "Linux":
        subprocess.run(["wsl", "-d", package.setting("WSL_DISTRO"), "--exec", "strip", package.wsl_path(folder / PROGRAMS[platform])], check=True)
    for name in package.PLAYER_FOLDERS:
        (folder / name).mkdir(exist_ok=True)
    package.link_games(folder)
    (folder / "Revision.txt").write_text(revision + "\n", encoding="utf-8")
    print(f"Built: {(folder / PROGRAMS[platform]).relative_to(package.REPO)}")
    return True


def run(platform, folder, seconds, scratch):
    """Runs the package in folder for some seconds with its settings and saves in scratch: the text of its log, and how it ended
    if it did."""
    profile = scratch / "profile"
    if platform == "Windows":
        # A profile beside the program is found before the player's own: the package runs from a copy that has one.
        copy = scratch / "Weltall"
        shutil.copytree(folder, copy, copy_function=os.link, ignore=shutil.ignore_patterns("Portable", "Assets", "Mods"))
        profile = copy / "Portable"
        profile.mkdir()
        # Without this mark the game brings the player's own settings and saves into a new profile.
        (profile / ".profile-imported").touch()
        process = subprocess.Popen([str(copy / PROGRAMS[platform])], env={**os.environ, **UNATTENDED})
        try:
            ended = f"exited with status {process.wait(timeout=seconds)}"
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            ended = None
    else:
        script = scratch / "run.sh"
        script.write_text(f'timeout --signal=KILL {seconds} "{package.wsl_path(folder / PROGRAMS[platform])}"\n', encoding="utf-8", newline="\n")
        place = package.wsl_path(scratch)
        status = subprocess.run(in_wsl(script, **UNATTENDED, XDG_CONFIG_HOME=f"{place}/profile", XDG_DATA_HOME=f"{place}/profile"),
                                creationflags=package.CREATE_NO_WINDOW).returncode
        ended = None if status in (124, 137) else f"exited with status {status}"
    logs = sorted(profile.rglob("Logs/*.log"))
    return logs[-1].read_text(encoding="utf-8", errors="replace") if logs else "", ended


def check(platform, seconds):
    """Runs the package, then reads its log; a Linux program must also ask for no newer C library than GLIBC."""
    folder = BUILDS / platform
    program = folder / PROGRAMS[platform]
    if not program.is_file():
        print(f"No {platform} package to check in {folder.relative_to(package.REPO)}")
        return False
    if platform == "Linux":
        needed = recomplauncher.glibc_needed(program)
        if tuple(int(part) for part in needed.split(".")) > GLIBC:
            print(f"FAILED: the program needs glibc {needed}")
            return False
    # On the package's own drive, where its files can be linked.
    with tempfile.TemporaryDirectory(dir=BUILDS, ignore_cleanup_errors=True) as scratch:
        text, ended = run(platform, folder, seconds, Path(scratch))
    log_path = package.BUILDS / f"Sdl-{platform}-check.log"
    log_path.write_text(text, encoding="utf-8")
    documents = len(list((folder / "Story").glob("*/*.txt")))
    missing = [line for line in [*package.STARTED, f"Story documents read: {documents}"] if line not in text]
    if not re.search(r"Found [1-9][0-9]* of the game's discs", text):
        missing.append("a recognized game disc")
    failures = [line for line in text.splitlines() if any(mark in line for mark in package.FAILED)]
    for line in failures[:10]:
        print("  " + line)
    if ended is None and not missing and not failures:
        print(f"Ran for {seconds} s (log: {log_path.relative_to(package.REPO)})")
        return True
    print(f"FAILED: {ended or 'ran on'}, its log lacks {missing} (log: {log_path.relative_to(package.REPO)})")
    return False


def archive(platform):
    """Writes the package, its discs left out, and its symbols as zip archives in RELEASES."""
    folder = BUILDS / platform
    name = f"Weltall-{(folder / 'Revision.txt').read_text(encoding='utf-8').strip()}-SDL-{platform}"
    package.RELEASES.mkdir(parents=True, exist_ok=True)
    kept = {"games"} | {kept.casefold() for kept in package.RETAINED_FOLDERS}
    files = sorted(path for path in folder.rglob("*") if path.is_file() and path.relative_to(folder).parts[0].casefold() not in kept)
    release = package.RELEASES / f"{name}.zip"
    package.write_zip(release, folder, files, ["Games", *package.PLAYER_FOLDERS], {folder / PROGRAMS[platform]} if platform == "Linux" else None)
    symbols = built_folder(platform) / ("WeltallSdl.pdb" if platform == "Windows" else "WeltallSdl.debug")
    symbols_archive = package.RELEASES / f"{name}-symbols.zip"
    package.write_zip(symbols_archive, symbols.parent, [symbols])
    unpacked = sum(path.stat().st_size for path in files)
    print(f"{release.relative_to(package.REPO)}: {release.stat().st_size / 2**20:.1f} MiB, {unpacked / 2**20:.1f} MiB unpacked; "
          f"symbols {symbols_archive.stat().st_size / 2**20:.1f} MiB")


def main():
    sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--platform", default="Windows", choices=sorted(PRESETS), help="the platform to package for (default: Windows)")
    parser.add_argument("--revision", default="HEAD", help="the commit to build (default: HEAD)")
    parser.add_argument("--check-only", action="store_true", help="check the existing package without building")
    parser.add_argument("--check-seconds", type=int, default=30, help="how long the check runs the package")
    parser.add_argument("--archive", action="store_true", help="write a package that ran as a zip archive in out/releases")
    args = parser.parse_args()
    if not args.check_only:
        revision = subprocess.run(["git", "-C", str(package.REPO), "rev-parse", "--short", args.revision], capture_output=True, text=True, check=True).stdout.strip()
        print(f"Exporting {revision} into {PROJECT.relative_to(package.REPO)}")
        package.export_revision(args.revision, PROJECT, PROJECT_PATHS)
        BUILDS.mkdir(parents=True, exist_ok=True)
        if not build(args.platform, revision):
            return 1
    if not check(args.platform, args.check_seconds):
        return 1
    if args.archive:
        archive(args.platform)
    return 0


if __name__ == "__main__":
    sys.exit(main())
