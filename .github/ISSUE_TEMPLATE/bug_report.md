---
name: Bug report
about: Report a crash, a game error, or behavior that differs from the original
labels: bug
---

**What happened**
Describe the problem and what you expected to happen.

**What you were doing**
Where were you in the game? What did you do just before the problem? Include steps to reproduce it if you can.

**Versions**
Which download of Weltall are you using? The file name is enough, for example `Weltall-1.1.1-Windows-x64.zip`. Which version of the game do you play: USA, Japanese, the undub or a translation? Do you use any mods or texture packs?

**Log or crash report**
- **The game stopped with an error message:** attach the log file it names. On Android, tap **Save the log** and attach the zip file.
- **The game crashed on Windows or Linux:** zip and attach the newest folder in `%LOCALAPPDATA%\Romasters\Weltall\Saved\Crashes` (Windows) or `~/.config/Epic/Weltall/Saved/Crashes` (Linux). If you made a `Portable` folder, look in `Portable/Saved/Crashes`.
- **The game closed by itself on Android:** open it again, go to **Options → Saves → Save the log** and attach the zip file. If you use ADB, also run `adb logcat -b crash -d` right after the crash and attach what it prints.

**A save**
If you have a save from just before the problem, please zip and attach it. Save files are in `%LOCALAPPDATA%\Romasters\Weltall\Saves` (Windows) or `~/.local/share/Romasters/Weltall/Saves` (Linux), for example `Card1\No04.sav`. The Japanese version's are in the `Japan` folder there. On Android, **Options → Saves → Back up saves** puts them all in one zip file.

**Your system**
Which operating system, graphics card and controller are you using? On Android, which phone or tablet?
