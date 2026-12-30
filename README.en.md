# DarkKeys

A lightweight tool that turns off the keyboard backlight on Lenovo laptops at startup.

## Features

- Turns the keyboard backlight off once at every Windows sign-in, then exits immediately (no resident process, no tray icon, no timers)
- You can still switch the backlight freely with Fn+Space at any time — nothing interferes
- A simple settings window with a single **Start with Windows** checkbox
- A **Check for updates** button: when a newer release exists, it shows a download link you can click

## Usage

1. Put `DarkKeys.exe` in a permanent folder (e.g. `D:\Tools\DarkKeys\`)
2. Double-click it, tick **Start with Windows**, and click **OK**
3. Done. The keyboard backlight will be turned off at every sign-in

If you move `DarkKeys.exe`, open it from the new location and click **OK** once — the autostart path updates automatically.

## Requirements

- Windows 10 / 11 x64
- Works on Lenovo laptops with the Lenovo Energy Management driver (Xiaoxin / IdeaPad / ThinkBook) or the Lenovo Power Management driver (ThinkPad)

## Command line

```
DarkKeys.exe /startup             used by autostart: turns the backlight off, then exits
DarkKeys.exe /autostart on|off    enable / disable start with Windows
```

## Uninstall

Open DarkKeys, untick **Start with Windows**, click **OK**. No other files are written.

## Privacy

No network access unless you click **Check for updates** (queries the Gitee releases API). No logs, no background process.

## Build

Requires MinGW-w64:

```sh
cd src
sh build.sh
```

The build output goes to `dist/DarkKeys.exe`.
