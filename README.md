# GridLock'd

A 2D top-down pixel-art parking game for Linux. You drive **only your own car**
out of a tight parking lot to a marked exit; every other parked car and every
wall is static. It is not a sliding puzzle: nothing but your own car ever
moves.

![Level 9, Delivery Day](docs/screenshot.png)

Twenty levels of rising difficulty are included, and new ones are just JSON files.
See `PLAN.md` and `specs/` (German) for the full design.

## Controls

| Key | Action |
| --- | --- |
| W / Up | Accelerate (brakes while rolling backwards) |
| S / Down | Reverse (brakes while rolling forwards) |
| A, D / Left, Right | Steer; the car only turns while it is moving |
| R, or click `[R] RESET` | Restart the level |
| Enter | Next level (on the result screen; after the last one, the menu) |
| Esc | Back to the menu |
| F11 | Switch between window and borderless fullscreen |

In the menu, the arrow keys or WASD select a level, Page Up and Page Down turn
the page, Enter or Space starts, and Esc quits. The mouse works too. All levels
are unlocked from the beginning.

Your car is the bright one with the white outline. Until you drive off, an arrow
points at it as well.

## Settings

Choose `SETTINGS` below the levels, or press O in the menu.

| Setting | Meaning |
| --- | --- |
| Display mode | Window, borderless (desktop resolution) or exclusive fullscreen |
| Resolution | Window size, or the resolution used in fullscreen |
| Refresh rate | Fullscreen only; otherwise the desktop decides |
| Scaling | Pixel perfect (whole multiples of 640×360) or fill (as large as the window allows) |
| FPS limit | 30 to 240, your display's rate, or unlimited |
| VSync | Syncs frames to the display |
| Show FPS | Small counter in the bottom right corner |

The first three take effect with `APPLY`. A new fullscreen mode has to be
confirmed within 10 seconds, otherwise the previous one comes back. The driving
simulation always runs at 120 Hz, whatever the frame rate.

Only modes that the system reports are offered. Under Wayland the game runs
through XWayland, which often lists a single refresh rate per resolution; use the
FPS limit there.

Settings are stored in `$XDG_CONFIG_HOME/gridlockd/settings.json` (normally
`~/.config/gridlockd/settings.json`). Delete the file to restore the defaults.
`--window 1280x720` forces a window for one run.

## Scoring

You start each level with 1000 points. Every collision costs 100, and every full
second over par costs 5. The clock starts with your first press of the
accelerator or reverse. Three stars need a run without collisions within par;
two stars need at least 600 points. A level is done as soon as your whole car is
inside the exit.

`--level N` skips the menu and starts the Nth level.

Your best result per level is stored in
`$XDG_DATA_HOME/gridlockd/progress.json` (normally
`~/.local/share/gridlockd/progress.json`). Delete the file to start over.

## Building

Requires CMake >= 3.28 and a C++20 compiler. Dependencies (raylib, nlohmann/json,
and, for tests, doctest) are fetched automatically by CMake via `FetchContent`
on first configure; no network access is needed afterwards.

```sh
cmake --preset release
cmake --build --preset release
./build/release/gridlockd
```

The `debug` preset builds the same targets with AddressSanitizer and
UndefinedBehaviorSanitizer enabled (on this project's own code only, not on
the fetched dependencies):

```sh
cmake --preset debug
cmake --build --preset debug
```

### Installing

```sh
cmake --install build/release --prefix ~/.local
```

This installs both programs, the levels, a desktop entry, the icon and the
licence texts of the bundled libraries. The result can be moved to another
place as a whole. To get a `.tar.gz` that runs right after unpacking
(`bin/gridlockd`), use:

```sh
cd build/release && cpack
```

The archive needs a distribution at least as recent (glibc, libstdc++) as the one
it was built on.

### Required system packages

Only X11 is supported for now (see "Wayland" below). You need a C++20
compiler, CMake, and the X11/OpenGL development headers raylib's windowing
backend needs to build.

**Arch / CachyOS:**

```sh
sudo pacman -S --needed base-devel cmake libx11 libxrandr libxinerama libxcursor libxi libxfixes mesa
```

**Debian / Ubuntu:**

```sh
sudo apt install build-essential cmake libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxfixes-dev libgl1-mesa-dev
```

**Fedora:**

```sh
sudo dnf install gcc-c++ cmake libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel libXfixes-devel mesa-libGL-devel
```

## Running the tests

```sh
ctest --preset release
# or, with sanitizers:
ctest --preset debug
```

## Levels

Every level is one file, `data/levels/NNN-slug.json`. Drop a new file in and
restart the game; there is no list to update and nothing to rebuild.

```json
{
  "formatVersion": 1,
  "name": "First Exit",
  "size": [320, 166],
  "parTime": 20,
  "start": { "pos": [40, 83], "angle": 0 },
  "exit": { "pos": [300, 83], "size": [36, 28], "angle": 0 },
  "cars": [{ "type": "sedan", "pos": [160, 40], "angle": 90, "color": 2 }],
  "walls": [{ "pos": [100, 20], "size": [40, 6], "angle": 0 }]
}
```

- `pos` is always the centre, in pixels from the top-left corner of the lot.
- Angles are in degrees: 0 points east, positive turns clockwise.
- Car types (length x width): `compact` 20x11, `sedan` 24x12, `van` 28x13,
  `truck` 38x14. Your own car is a sedan.
- Optional: `color` (0-5), `angle` of the exit and of walls, and a `scoring`
  object with `startScore`, `hitPenalty` and `secondPenalty`.

Invalid files are skipped, with the reason printed to stderr.

### Adding and checking a level

After dropping in a new `data/levels/NNN-slug.json` file, check it with the
`gridlock-check` tool (built alongside `gridlockd`): it validates the file,
runs the solver to make sure a path to the exit exists with a reserve margin,
and then drives that path through a real session with a simple bot to make
sure it is actually reachable with 0 collisions using normal key presses.

```sh
./build/release/gridlock-check data/levels/050-my-level.json
# or check every level at once:
./build/release/gridlock-check data/levels
```

A passing level prints one `OK` line with its path length, direction changes,
estimated time, bot time, expanded search nodes, solver time, and the level's
`parTime` next to the recommended par time (`actual/recommended`, see
`specs/06-level-inhalte.md`). A failing level prints `FAIL` plus the reason
(e.g. no path found, or a collision during the bot's drive-through) on an
indented line below it. `--no-bot` skips the (slower) bot check; `--json`
prints the same data as one JSON document instead. Exit code 0 means every
given level passed, 1 means at least one failed, 2 means the command itself
was called incorrectly. `gridlock-check data/levels` also runs as part of
`ctest`.

## Wayland

The game currently only requests an X11 window (raylib's bundled GLFW is built
with `GLFW_BUILD_X11` and without `GLFW_BUILD_WAYLAND`). Under Wayland, it
therefore runs through XWayland. Whether the canvas stays pixel-sharp under a
*fractional* desktop scale factor on XWayland has not been verified yet; it is
only confirmed sharp at integer window scales (see `specs/01-fundament.md`'s
acceptance criteria).

## Project structure

| Path | Content |
| --- | --- |
| `src/core/` | Rules without any graphics: driving, collisions, levels, scoring, progress, solver and bot |
| `src/game/` | The game itself: window, input, screens (`screens/`) and pixel art (`render/`) |
| `src/tools/` | `gridlock-check`, the level checker |
| `data/levels/` | One JSON file per level |
| `tests/` | Unit tests (doctest) |
| `packaging/` | Desktop entry, icon and third-party notices |
| `specs/`, `PLAN.md` | Design documents (German) |

## Licence

No licence has been chosen for this project yet. The licences of the bundled
libraries are listed in `packaging/THIRD_PARTY.md`.
