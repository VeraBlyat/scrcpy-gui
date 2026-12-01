# scrcpy-gui

A graphical launcher for [scrcpy](https://github.com/Genymobile/scrcpy), the tool that
mirrors and controls an Android device from a computer.

scrcpy itself is a command-line program with many options. scrcpy-gui shows those options in
tabs, lists the connected devices (through `adb`), builds the scrcpy command for you and runs
scrcpy as a separate program. Its output appears in a log panel inside the window.

It is written in C11 with [raylib](https://www.raylib.com/) and
[raygui](https://github.com/raysan5/raygui).

![The main window, Video tab](docs/screenshots/main-video.png)

*The main window.*

## Status

The project is in early development. Version in `CMakeLists.txt`: 0.1.0.

Done:

- The window: dark theme, IBM Plex Mono font, resizable layout, device sidebar, option tabs,
  sessions panel and log panel.
- The option table: 46 scrcpy options in 5 tabs (Video, Audio, Control, Window, Recording).
  See [docs/OPTIONS.md](docs/OPTIONS.md).
- Building the scrcpy command line from the chosen options (only non-default options are sent).
- Starting programs and reading their output without blocking the window (Windows).
- Listing devices with `adb devices -l` and connecting over Wi-Fi with `adb connect`.
- The application state (`src/app.c`): devices, options and up to 4 scrcpy sessions.

- The window is connected to the application state: real device list, refresh, Wi-Fi connect,
  Start / Stop / Restart / Remove of scrcpy sessions, the live log of each session.
- Option tabs generated from the option table, a search box across all tabs, help tooltips.

Planned:

- Pair a device, switch a USB device to Wi-Fi.
- The Configuration screen (paths of scrcpy and adb) and saving settings.
- The Camera, Virtual display and Advanced tabs.
- Linux and macOS builds, packaging.

## Requirements

To build (Windows):

- Windows 10 or 11, 64-bit.
- Visual Studio 2022 Build Tools with the **Desktop development with C++** workload.

To run:

- [scrcpy](https://github.com/Genymobile/scrcpy) and `adb`. By default scrcpy-gui runs
  `scrcpy` and `adb` by name, so both must be in your `PATH`. (The Configuration screen, which
  will let you pick their paths, is not done yet.)
- An Android device with USB debugging enabled.

## Build

From a normal Command Prompt or PowerShell, in the project folder:

```
scripts\build.bat
```

This finds Visual Studio, configures CMake with Ninja (Debug build) in the `build` folder,
builds everything and runs the tests. It ends with `Build and tests OK.`

The script takes three optional arguments (build folder, targets, test filter). See
[docs/BUILDING.md](docs/BUILDING.md) for details, Linux/macOS notes and troubleshooting.

## Run

The build copies the `assets` folder (the fonts) next to the program. If the fonts are not
found, the program prints `fonts not found, using the built-in font` and still runs.

## Project layout

| Path | What it holds |
|---|---|
| `src/util/` | Safe string helpers, `StringList`, `TextBuffer`. Standard C only. |
| `src/model/` | The option table and command-line building. Uses `util/` only. |
| `src/sys/` | Starting programs, talking to adb. OS code only in `*_win32.c` / `*_posix.c`. |
| `src/app.c` | Application state: devices, options, scrcpy sessions. |
| `src/ui/` | Theme, layout, widgets and screens (raylib + raygui). |
| `src/main.c` | Entry point and main loop. |
| `tests/` | One test program per `test_*.c` file. |
| `third_party/` | raylib source and `raygui.h`, vendored. Never edited. |
| `assets/fonts/` | By default it use IBM Plex Mono, copied next to the program at build time. |

## Documentation

Oh my god is no there what happened oh god

## Licenses

| Part | License | File |
|---|---|---|
| scrcpy-gui itself | **License not chosen yet.** | - |
| raylib | zlib/libpng | `third_party/raylib/LICENSE` |
| raygui | zlib | `third_party/raygui/LICENSE` |
| IBM Plex Mono font | SIL Open Font License 1.1 | `assets/fonts/OFL-LICENSE.txt` |

scrcpy and adb are not part of this project; They are separate programs, and you should treat them as such.
