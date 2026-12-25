"""The recomplauncher.json a desktop package carries beside its program, for RecompLauncher (recomplauncher.com).

The launcher installs a release from GitHub, checks the player's first disc and starts the game. It writes that disc's
path into Settings.txt's discs.folder, whose folder the game then reads both discs from where they lie; it backs up the
saves and save states and sends the newest log with a crash report. The paths follow the game's: the Portable folder
beside the program when there is one, else the user's own folders.
"""

import json
import mmap
import re
import struct
from pathlib import Path

NAME = "recomplauncher.json"
SCHEMA = "https://recomplauncher.com/schema/recomplauncher.json"
DISC_FILES = ["cue", "chd", "bin", "img", "iso"]
# The launcher takes the kinds of file a disc may be from its label's words, not from its formats: a .chd it would offer
# to convert, and a .cue it would swap for its .bin, unless the label names them.
KINDS = "(" + ", ".join(f".{kind}" for kind in DISC_FILES[:-1]) + f" or .{DISC_FILES[-1]})"
# Disc 1 alone is asked for: the game finds Disc 2 in its folder, and the launcher (0.90 Beta 69) puts every file dropped
# on its setup into the first disc's box, so a second disc's would replace it. Its serial, which the English discs made
# from the USA release keep; the size and CRC-32 of Redump's dump of the USA disc, which earn the "verified" badge.
DISC = {"id": "disc1", "label": f"Disc 1 {KINDS}, with Disc 2 in the same folder", "serial": "SLUS-00664", "size": 718738272,
        "crc32": "c75e45ff"}
PORTABLE = "{install}/Portable"
# Where each platform keeps the user's settings, saves and logs when the game is not portable. "before" is where the
# versions up to 1.1.0 kept the settings: the launcher writes there while that file exists, and the game then moves it.
USER = {
    "Windows": {"settings": "{local}/Romasters/Weltall", "before": "{local}/Weltall/Settings.txt", "saves": "{local}/Romasters/Weltall",
                "logs": "{local}/Romasters/Weltall/Saved/Logs"},
    "Linux": {"settings": "{config}/Romasters/Weltall", "before": "{config}/Weltall/Settings.txt", "saves": "{local}/Romasters/Weltall",
              "logs": "{config}/Epic/Weltall/Saved/Logs"},
}
PROGRAM = {"Windows": "Weltall.exe", "Linux": "Weltall.sh"}
SHT_GNU_VERNEED = 0x6FFFFFFE
GLIBC_VERSION = re.compile(rb"GLIBC_(\d+(?:\.\d+)+)")


def manifest(platform, glibc=None):
    """The manifest of a package for platform ("Windows" or "Linux"); glibc is the oldest a Linux program runs with."""
    user = USER[platform]
    inputs = [{"id": DISC["id"], "label": DISC["label"], "role": "disc", "formats": [{"type": "file", "extensions": DISC_FILES}],
               "check": {"ids": [DISC["serial"]]}, "dumps": [{"name": "USA", "size": DISC["size"], "crc32": DISC["crc32"]}]}]
    saves = [f"{PORTABLE}/Saves", f"{PORTABLE}/States", f"{user['saves']}/Saves", f"{user['saves']}/States"]
    system = ({"windows": {"version": "10", "graphics": {"d3d12": "12_0"}}} if platform == "Windows"
              else {"linux": {"glibc": glibc, "graphics": {"vulkan": "1.3"}}})
    return {
        "$schema": SCHEMA,
        "format": 1,
        "name": "Weltall",
        "inputs": inputs,
        "start": {"program": [PROGRAM[platform]]},
        "config": [{
            "format": "ini",
            "file": [{"path": f"{PORTABLE}/Settings.txt", "if": PORTABLE}, {"path": user["before"], "if": user["before"]},
                     {"path": f"{user['settings']}/Settings.txt"}],
            "game_path": "discs.folder",
        }],
        "saves": saves,
        "folders": {
            "saves": [{"path": f"{PORTABLE}/Saves", "if": PORTABLE}, {"path": f"{user['saves']}/Saves"}],
            "logs": [{"path": f"{PORTABLE}/Saved/Logs", "if": PORTABLE}, {"path": user["logs"]}],
        },
        "system": system,
    }


def glibc_needed(program):
    """The newest glibc version the ELF program's symbols ask for, as "2.28": the oldest glibc it runs with."""
    with open(program, "rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
        if data[:4] != b"\x7fELF" or data[4] != 2 or data[5] != 1:
            raise ValueError(f"{program} is not a 64-bit little-endian ELF program")
        section_offset = struct.unpack_from("<Q", data, 0x28)[0]
        entry_size, count = struct.unpack_from("<HH", data, 0x3A)
        # Each section header: name, type, flags, address, offset, size, link, info, alignment, entry size.
        sections = [struct.unpack_from("<IIQQQQIIQQ", data, section_offset + index * entry_size) for index in range(count)]
        versions = []
        for section in sections:
            if section[1] != SHT_GNU_VERNEED:
                continue
            strings = sections[section[6]][4]
            at = section[4]
            for _ in range(section[7]):
                _, aux_count, _, aux, following = struct.unpack_from("<HHIII", data, at)
                needed = at + aux
                for _ in range(aux_count):
                    _, _, _, name, next_aux = struct.unpack_from("<IHHII", data, needed)
                    found = GLIBC_VERSION.fullmatch(data[strings + name:data.find(b"\0", strings + name)])
                    if found:
                        versions.append(tuple(int(part) for part in found.group(1).split(b".")))
                    needed += next_aux
                at += following
    if not versions:
        raise ValueError(f"{program} asks for no glibc version")
    return ".".join(map(str, max(versions)))


def write(package, platform, program):
    """Writes the manifest of the platform's package folder, whose game program is program; its path."""
    glibc = glibc_needed(program) if platform == "Linux" else None
    path = Path(package) / NAME
    path.write_text(json.dumps(manifest(platform, glibc), indent=2) + "\n", encoding="utf-8")
    return path
