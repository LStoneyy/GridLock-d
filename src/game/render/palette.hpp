#pragma once

#include <array>
#include <cstdint>

// Raylib-free: the game's one fixed colour palette. Every pixel any rendering code produces
// must come from here by name (see specs/07-pixel-art.md); this header must stay free of any
// raylib include so it can be used by the headless render tests (see tests/test_sprites.cpp).

namespace gridlock::render {

// A plain opaque-or-not RGBA colour. a == 0 is used only as a sentinel inside a Sprite grid
// ("no pixel here", see sprites.hpp); every colour actually painted onto a Raster (see
// raster.hpp) has a == 255 and is one of the kPalette entries below.
struct Rgba {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    friend bool operator==(const Rgba& lhs, const Rgba& rhs) {
        return lhs.r == rhs.r && lhs.g == rhs.g && lhs.b == rhs.b && lhs.a == rhs.a;
    }
    friend bool operator!=(const Rgba& lhs, const Rgba& rhs) { return !(lhs == rhs); }
};

inline constexpr Rgba kTransparent{0, 0, 0, 0};

// Neutral/functional colours, reused across world, HUD and every vehicle's trim/glass/lights
// so the whole palette stays well under the 32-colour budget.
inline constexpr Rgba kBlack{12, 12, 14, 255};              // letterbox border, tyres
inline constexpr Rgba kAsphalt{58, 58, 64, 255};             // road base
inline constexpr Rgba kAsphaltGrain{50, 50, 56, 255};        // road grain speckle + cast shadows
inline constexpr Rgba kFieldSurround{24, 24, 32, 255};       // area around a smaller-than-field level; HUD bar bg
inline constexpr Rgba kWallTop{152, 152, 160, 255};          // lit top face of walls; parking lines
inline constexpr Rgba kWallEdge{40, 40, 46, 255};            // dark wall collision edge; exit stripe dark half
inline constexpr Rgba kTrim{112, 112, 120, 255};             // window trim/bumpers/seams; hover highlight
inline constexpr Rgba kGlass{150, 185, 205, 255};            // windscreen/windows
inline constexpr Rgba kWhite{235, 235, 230, 255};            // HUD text; headlights/reverse light; exit stripe light
inline constexpr Rgba kTailDim{110, 35, 35, 255};            // tail light lens, off
inline constexpr Rgba kTailBright{235, 70, 70, 255};         // brake light; HUD over-par/penalty/flash text
inline constexpr Rgba kFlashYellow{255, 210, 60, 255};       // HUD hit-flash alternate colour; bright spark
inline constexpr Rgba kExitTint{26, 58, 42, 255};            // exit zone ground tint

// The six parked-car body colours (indexed by ParkedCar::color, see core/level.hpp) plus
// their shaded (dark) variant, used for the body/bodyDark sprite roles (see sprites.hpp).
// None of these equals kPlayerBody, so the player's car is never confused with a parked one.
struct CarColor {
    Rgba body;
    Rgba dark;
};

inline constexpr std::array<CarColor, 6> kCarColors = {{
    {{190, 60, 55, 255}, {110, 35, 32, 255}},    // red
    {{215, 120, 40, 255}, {130, 70, 25, 255}},   // orange
    {{210, 175, 55, 255}, {130, 105, 30, 255}},  // gold
    {{70, 140, 80, 255}, {40, 85, 48, 255}},     // green
    {{70, 110, 170, 255}, {42, 66, 104, 255}},   // blue
    {{130, 90, 160, 255}, {78, 54, 98, 255}},    // purple
}};

// The player's own unique colour (teal), never used by a parked car, plus a light shade used
// only for its roof pattern (see sprites.hpp), so it reads as the player car even in
// greyscale or colour-blind play.
inline constexpr Rgba kPlayerBody{60, 180, 185, 255};
inline constexpr Rgba kPlayerDark{35, 110, 112, 255};
inline constexpr Rgba kPlayerLight{200, 245, 245, 255};

// Every opaque colour used anywhere, for the "at most 32, no duplicates" check (see
// tests/test_sprites.cpp). Keep this in sync when adding a colour above.
inline constexpr std::array<Rgba, 13 + 6 * 2 + 3> kPalette = {{
    kBlack, kAsphalt, kAsphaltGrain, kFieldSurround, kWallTop, kWallEdge, kTrim, kGlass, kWhite,
    kTailDim, kTailBright, kFlashYellow, kExitTint,
    kCarColors[0].body, kCarColors[0].dark, kCarColors[1].body, kCarColors[1].dark,
    kCarColors[2].body, kCarColors[2].dark, kCarColors[3].body, kCarColors[3].dark,
    kCarColors[4].body, kCarColors[4].dark, kCarColors[5].body, kCarColors[5].dark,
    kPlayerBody, kPlayerDark, kPlayerLight,
}};

}  // namespace gridlock::render
