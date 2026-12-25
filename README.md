# GridLock'd

A 2D top-down pixel-art parking game for Linux. You drive **only your own car**
out of a tight parking lot to a marked exit; every other parked car and every
wall is static. It is not a sliding puzzle: nothing but your own car ever
moves.

Status: phase 1 (foundation) only. There is a window with a sharp, integer-
scaled low-resolution canvas and a fixed-step main loop, but no vehicle,
levels, or HUD yet. See `PLAN.md` and `specs/` for the full design and the
remaining phases.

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

## Wayland

The game currently only requests an X11 window (raylib's bundled GLFW is built
with `GLFW_BUILD_X11` and without `GLFW_BUILD_WAYLAND`). Under Wayland, it
therefore runs through XWayland. Whether the canvas stays pixel-sharp under a
*fractional* desktop scale factor on XWayland has not been verified yet; it is
only confirmed sharp at integer window scales (see `specs/01-fundament.md`'s
acceptance criteria).
