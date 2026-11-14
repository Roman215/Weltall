"""What package.py does differently for a Mac package, built on a Mac.

The package is Weltall.app in out/builds/<Configuration>/Mac, whatever the configuration (Unreal adds the configuration's
name to a Shipping or DebugGame app and its executable; the app is renamed, its executable is not). The game keeps its discs, Mods and Assets in
~/Library/Application Support/Weltall (nobody looks inside an app, and a downloaded one runs from a place the system
chooses), so no Games folder is linked beside it; its check hands the checkout's Games folder to the game with -Games=.
The builder's home folder is taken out of the executable, which would otherwise carry their user name to every player.

The check starts the app with its real renderer and sound: a build whose renderer is wrong starts well enough without
one and crashes at its first draw. It passes only if the app still runs
after its seconds, wrote a log that shows it running, and left no crash report in ~/Library/Logs/DiagnosticReports.
A window opens on the desktop for those seconds,
and the screen has to be unlocked: the game starts full screen, and on a locked screen it waits for that without end.

The players' file is a compressed disk image holding the app, the Docs folder and a link to Applications. The app is
copied into it with ditto, which keeps the bundle's symbolic links, execute bits and code signature. The app is signed ad hoc by the engine; signing for distribution is not done here (the README says how a player
opens an unsigned app).
"""

import plistlib
import shutil
import subprocess
import time
from pathlib import Path

APP = "Weltall.app"
GAME_LOG = Path.home() / "Library" / "Logs" / "Weltall" / "Weltall.log"
CRASH_REPORTS = Path.home() / "Library" / "Logs" / "DiagnosticReports"


def tools(ue_root):
    """The scripts that run UnrealBuildTool and RunUAT in an engine install or source build (they find the engine's own
    .NET, which UnrealBuildTool's program alone does not)."""
    batch_files = Path(ue_root) / "Engine" / "Build" / "BatchFiles"
    return str(batch_files / "Mac" / "Build.sh"), str(batch_files / "RunUAT.sh")


def executable(package):
    """The program inside the package's app, named by the bundle itself; None if there is no app."""
    plist = package / APP / "Contents" / "Info.plist"
    if not plist.is_file():
        return None
    program = package / APP / "Contents" / "MacOS" / plistlib.loads(plist.read_bytes())["CFBundleExecutable"]
    return program if program.is_file() else None


def name_app(package, configuration):
    """Renames a Shipping or DebugGame package's app to Weltall.app, the name a Development one already has."""
    built = package / f"Weltall-Mac-{configuration}.app"
    if built.is_dir():
        built.rename(package / APP)


def home_spellings(home):
    """A home folder's path as a built program can hold it (bytes or UTF-16), each with a stand-in of the same length."""
    stand_in = "/" + "build".ljust(len(home) - 1, "_")[:len(home) - 1]
    return [(home.encode(encoding), stand_in.encode(encoding)) for encoding in ("utf-8", "utf-16-le")]


def remove_home_paths(package):
    """Keeps the builder's home folder, and with it their user name, out of the app: the executable names the sources and
    object files it was built from. Strips its debug map (the symbols come from the unstripped build, whose UUID it keeps)
    and overwrites the paths compiled into it. Changes the executable, so the app is signed afterwards."""
    program = executable(package)
    subprocess.run(["strip", "-S", str(program)], check=True, capture_output=True)
    spellings = home_spellings(str(Path.home()))
    for path in sorted((package / APP).rglob("*")):
        if path.is_symlink() or not path.is_file():
            continue
        data = path.read_bytes()
        if not any(home in data for home, _ in spellings):
            continue
        if path != program:
            raise RuntimeError(f"{path} names the builder's home folder")
        for home, stand_in in spellings:
            data = data.replace(home, stand_in)
        path.write_bytes(data)


def stamp_version(package, version):
    """Gives the app the game's name and version in place of the engine's, and signs it again (ad hoc, keeping the engine's
    entitlements: the plist is part of what the signature covers)."""
    app = package / APP
    plist = app / "Contents" / "Info.plist"
    info = plistlib.loads(plist.read_bytes())
    info["CFBundleName"] = "Weltall"
    info["CFBundleShortVersionString"] = version
    info["CFBundleVersion"] = version
    plist.write_bytes(plistlib.dumps(info))
    subprocess.run(["codesign", "--force", "--deep", "--sign", "-", "--preserve-metadata=entitlements,flags", str(app)],
                   check=True, capture_output=True)
    subprocess.run(["codesign", "--verify", "--deep", "--strict", str(app)], check=True, capture_output=True)


def crash_reports_since(started):
    """The game's crash reports written after started (a time.time() value)."""
    if not CRASH_REPORTS.is_dir():
        return []
    return sorted(path for path in CRASH_REPORTS.glob("Weltall-*.ips") if path.stat().st_mtime >= started)


def run(package, seconds, games, log_path):
    """Runs the package's app for some seconds with its real renderer, the game's log copied to log_path: None if it still
    ran and left no crash report, else how it ended."""
    program = executable(package)
    if program is None:
        raise RuntimeError(f"no Mac package to check in {package}")
    started = time.time()
    GAME_LOG.unlink(missing_ok=True)
    # Nothing is attached to its input or output: the game's log is where it writes (it stops when its input closes).
    process = subprocess.Popen([str(program), f"-Games={games}", "-unattended", "-nosound"],
                               stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    ended = None
    try:
        status = process.wait(timeout=seconds)
        ended = f"exited with status {status}"
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()
    log_path.parent.mkdir(parents=True, exist_ok=True)
    if GAME_LOG.is_file():
        shutil.copyfile(GAME_LOG, log_path)
    else:
        log_path.write_text("", encoding="utf-8")
    # The report is written a moment after the crash.
    time.sleep(3)
    reports = crash_reports_since(started)
    if reports:
        ended = ended or "crashed"
        ended += f" (crash report: {reports[-1]})"
    return ended


def symbols(built, name, destination):
    """Writes the debug symbols of the built executable called name (an unstripped one in the project's Binaries/Mac) as a
    zip of its .dSYM; the engine does not make one. False if there is nothing to write."""
    program = built / name
    if not program.is_file():
        return False
    bundle = built / f"{name}.dSYM"
    shutil.rmtree(bundle, ignore_errors=True)
    subprocess.run(["dsymutil", str(program), "-o", str(bundle)], check=True, capture_output=True)
    destination.unlink(missing_ok=True)
    subprocess.run(["ditto", "-c", "-k", "--keepParent", str(bundle), str(destination)], check=True)
    shutil.rmtree(bundle, ignore_errors=True)
    return True


def archive(package, docs, stage, release):
    """Writes release, a disk image of Weltall.app and the Docs folder, the player's folders left out, with a link to
    Applications to drag the app to."""
    shutil.rmtree(stage, ignore_errors=True)
    stage.mkdir(parents=True)
    subprocess.run(["ditto", str(package / APP), str(stage / APP)], check=True)
    if docs.is_dir():
        subprocess.run(["ditto", str(docs), str(stage / "Docs")], check=True)
    (stage / "Applications").symlink_to("/Applications")
    release.unlink(missing_ok=True)
    subprocess.run(["hdiutil", "create", "-volname", "Weltall", "-srcfolder", str(stage), "-fs", "HFS+", "-format", "UDZO",
                    str(release)], check=True, capture_output=True)
    shutil.rmtree(stage, ignore_errors=True)
