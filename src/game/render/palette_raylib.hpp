#pragma once

#include <raylib.h>

#include "game/render/palette.hpp"

// The one place an Rgba (see palette.hpp) is converted to raylib's own Color, so every other
// render file can stay raylib-free and unit-testable.

namespace gridlock::render {

inline constexpr Color toRaylib(Rgba c) { return Color{c.r, c.g, c.b, c.a}; }

}  // namespace gridlock::render
