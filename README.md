# Chess Clock (C++ / Qt 6)

An advanced chess clock for the Linux desktop: game stages based on move count, a separate time
control for each player, Fischer / Bronstein / Delay increments, time penalties, keyboard-driven
play and loadable presets.

## Prerequisites

Building from source needs:

| Requirement | Version | Ubuntu / Debian package |
|---|---|---|
| C++17 compiler | GCC 9+ or Clang 10+ | `build-essential` |
| CMake | 3.21+ | `cmake` |
| Qt 6 (Widgets module) with development files | 6.4+ | `qt6-base-dev` |
| OpenGL development headers (Qt's CMake config looks for them) | any | `libgl1-mesa-dev` |

Supported systems:

| System | Qt 6 in the distro | Status |
|---|---|---|
| Ubuntu 24.04 | 6.4 | Primary target (developed and used here) |
| Ubuntu 22.04 | 6.2 | Should work: the `.deb` is built on 22.04 by the CI workflow, and the code only uses Qt 6.0-era APIs |
| Ubuntu 20.04 and older | none | Not supported: no Qt 6 packages in the official repositories |

Running it needs a desktop session (X11 or Wayland) and the Qt 6 runtime libraries, which
`qt6-base-dev` already pulls in. Ubuntu 24.04 ships Qt 6.4, which is what this was developed against.

On other distributions, install the equivalents, for example Fedora: `gcc-c++ cmake qt6-qtbase-devel`;
Arch: `base-devel cmake qt6-base`.

## Install from the .deb

Download `chessclockadv_1.0_amd64.deb` from the [Releases page](https://github.com/MarkRock69/chess-clock/releases), then:

```bash
sudo apt install ./chessclockadv_1.0_amd64.deb
chessclock            # or start "Chess Clock" from your app menu
```

Remove it with `sudo apt remove chessclockadv`. Your presets and settings in `~/.local/share/chessclock/`
are left alone.

The package is built on Ubuntu 22.04, so it installs on 22.04 and newer (and on Debian 12 and newer);
`apt` pulls in the Qt 6 libraries it needs.

## Windows

Windows 10 or 11, 64-bit. From the [Releases page](https://github.com/MarkRock69/chess-clock/releases) download either:

* `chessclockadv-<version>-windows-setup.exe`: an installer (Start menu entry, optional desktop shortcut, uninstaller).
* `chessclockadv-<version>-windows.zip`: portable. Unzip anywhere and run `chessclock.exe`; nothing else to install.

The files are not code-signed, so Windows SmartScreen may say "Windows protected your PC": click
**More info**, then **Run anyway**.

Presets and settings live in `%APPDATA%\chessclock\` (the `presets` folder is inside it); "Open presets
folder" in Settings opens it. Everything else works as on Linux.

To build it yourself you need Visual Studio 2022 (the "Desktop development with C++" workload), CMake and
Qt 6 for MSVC 2022 64-bit, then:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:\Qt\6.8.0\msvc2022_64
cmake --build build --config Release
C:\Qt\6.8.0\msvc2022_64\bin\windeployqt.exe --release --no-translations build\Release\chessclock.exe
```

(adjust the Qt path to your installation). `windeployqt` copies the Qt DLLs next to the program.

## Build and run (Linux)

```bash
sudo apt install build-essential cmake qt6-base-dev libgl1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/chessclock
```

Optional: `cmake --install build --prefix ~/.local` puts the binary in `~/.local/bin` and adds a
"Chess Clock" launcher to your app menu.

Engine tests (plain C++, no Qt needed): `ctest --test-dir build --output-on-failure`

## Releases

Each release carries these files:

* `chessclockadv_<version>_amd64.deb`: Ubuntu/Debian package.
* `chessclockadv-<version>-windows-setup.exe` and `chessclockadv-<version>-windows.zip`: Windows installer and portable build.
* `chessclockadv-<version>-linux.tar.gz`: the source package. Unpack it and follow the build steps above.

Pushing a tag such as `v1.0` runs the GitHub Actions workflow in `.github/workflows/build.yml`. It builds
and tests the app on Ubuntu 22.04 and on Windows, builds the packages, checks that each one installs and
starts, and then attaches everything to the release for that tag.

To build the Linux package yourself: `cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr && cmake --build build -j && (cd build && cpack -G DEB)`.

## Controls

| Key | Action |
|---|---|
| Space / Enter | Start the game (starts White's clock), then register a move |
| Click the side whose clock is running | Ends that player's move, same as Space / Enter |
| Click White's side before the game starts | Starts the game, same as Space / Enter |
| P | Pause / resume |
| Ctrl+R | Reset (asks first if a game is in progress; can be turned off in Settings) |
| Alt+S | Settings |
| F11 | Fullscreen |
| Shift+W / Alt+W | Add / remove the penalty amount on White's clock |
| Shift+B / Alt+B | Add / remove the penalty amount on Black's clock |

Clicking the side that is waiting does nothing, and neither does clicking while paused or after a flag has fallen.
Presses are ignored while paused or after a flag falls. Holding the key down does not register extra moves.
The `+` / `−` buttons on each side (or the Shift/Alt shortcuts above) add or remove the penalty amount (default 30 s) from that side's own clock.
Setting the penalty amount to 0 in Settings hides the buttons and makes the shortcuts do nothing.
Adding time to a side whose flag fell revives the game (paused) if the clock ends above zero.

## Time controls

Every time field (starting time, increments, stage times, penalty, tenths threshold) has a separate
tenths-of-a-second box, so values like 2.5 s are possible. In preset files, times are plain seconds and
may be fractional (e.g. `"increment_seconds": 2.5`).

* **Stages off:** each player has their own time, increment type and increment amount, or tick
  "Unify time settings" to use a single section for both players.
  "Copy to Black/White" copies one side to the other; an **Undo** button appears right under it and
  disappears as soon as anything else is changed.
* **Stages on:** one shared list of stages. Each stage has a move count (per player) and its own time,
  increment type and increment. The last stage runs for the rest of the game.
  Default behaviour is FIDE style: the stage's time is *added* to the time remaining when a player
  completes the last move of the previous stage. You can switch to *replace*.
  A move earns the increment of the stage it was played in.
* **Increments:** Fischer (added after each move), Bronstein (time spent is returned, up to the
  increment), Delay (the clock waits for the increment before counting down each turn).

## Display

Vertical, horizontal or diagonal split (the diagonal can run top-right to bottom-left, or top-left to bottom-right); choose which side White plays on; tenths of a second
always / only below N seconds (default 15 s) / never; penalty amount; beep when a flag falls
(uses the system beep via `QApplication::beep()`); whether Reset asks for confirmation.

## Presets

Presets live in `~/.local/share/chessclock/presets/` (Windows: `%APPDATA%\chessclock\presets\`). On first run the 11 built-in presets are copied there.
Use "Save current as preset…" in Settings, or drop your own `.json` file into the folder
(then click Refresh). Files that cannot be read are listed in red in the Settings dialog.
"Restore built-ins" copies back any missing built-in files without overwriting anything.

```json
{
  "name": "My control",
  "stages_enabled": false,
  "white": { "time_seconds": 300, "increment_type": "fischer", "increment_seconds": 3 },
  "black": { "time_seconds": 180, "increment_type": "delay",   "increment_seconds": 2 }
}
```

* `increment_type`: `fischer`, `bronstein` or `delay`.
* Shorthand: `"both": {...}` fills in whichever of `white` / `black` is missing.
* With stages: `"stages_enabled": true`, optional `"stage_time_mode": "add"` (or `"replace"`), and
  `"stages": [ {"moves": 40, "time_seconds": 5400, "increment_type": "fischer", "increment_seconds": 30},
  {"moves": 0, "time_seconds": 1800, ...} ]` (the last stage's `moves` is ignored).

Your last-used settings are stored in `~/.local/share/chessclock/settings.json`.

## License

GPL-3.0, see [LICENSE](LICENSE).
