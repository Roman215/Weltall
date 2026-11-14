---
name: Bug report
about: Report a crash, a game error, or behavior that differs from the original
labels: bug
---

**What happened**
Describe the problem and what you expected to happen.

**What you were doing**
Where were you in the game? What did you do just before the problem? Include steps to reproduce it if you can.

**Game version**
Which build are you using? The download's filename is enough, for example `Weltall-1.0.5-Windows-x64.zip` or `Weltall-1.0.5-Mac-arm64.dmg`.

**Log or crash report**
If the game stopped with an error on screen, attach the log file it names. If it crashed, zip and attach the newest folder in `%LOCALAPPDATA%\Weltall\Saved\Crashes` (Windows) or `~/.config/Epic/Weltall/Saved/Crashes` (Linux). On a Mac, attach the newest `Weltall-*.ips` in `~/Library/Logs/DiagnosticReports` and `~/Library/Logs/Weltall/Weltall.log`. On Android, tap **Save the log** on the error screen, or under **Options → Saves** after a crash, and attach the zip file it saves.
If Android drops to the launcher, reopen the game and export the logs from Options. If you use ADB, also capture `adb logcat -b crash -d` immediately after the crash.

**A save**
If you have a save from just before the problem, please zip and attach it. Save files are in `%LOCALAPPDATA%\Weltall\Saves` (Windows) or `~/.local/share/Weltall/Saves` (Linux) or `~/Library/Application Support/Weltall/Saves` (macOS), for example `Card1\No04.sav`. On Android, **Back up saves** under **Options → Saves** writes them all into one zip file.

**Your system**
Which operating system, graphics card and controller are you using? On a Mac, which model and macOS version? On Android, which phone or tablet?
