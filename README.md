# GridLock'd

A 2D top-down pixel-art parking game for Linux. You drive **only your own car**
out of a tight parking lot to a marked exit; every other parked car and every
wall is static. It is not a sliding puzzle: nothing but your own car ever
moves.

Status: in development. Levels load from JSON and are drivable with collisions;
scoring and the real HUD follow. See `PLAN.md` and `specs/` for the full design and the
remaining phases.

## Controls

| Key | Action |
| --- | --- |
| W / Up | Accelerate (brakes while rolling backwards) |
| S / Down | Reverse (brakes while rolling forwards) |
| A, D / Left, Right | Steer; the car only turns while it is moving |
| R | Reset |
| F11 | Fullscreen |
| Esc | Quit |

## Building

Requires CMake >= 3.24 and a C++20 compiler. Dependencies (raylib, nlohmann/json,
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

## Wayland

The game currently only requests an X11 window (raylib's bundled GLFW is built
with `GLFW_BUILD_X11` and without `GLFW_BUILD_WAYLAND`). Under Wayland, it
therefore runs through XWayland. Whether the canvas stays pixel-sharp under a
*fractional* desktop scale factor on XWayland has not been verified yet; it is
only confirmed sharp at integer window scales (see `specs/01-fundament.md`'s
acceptance criteria).
