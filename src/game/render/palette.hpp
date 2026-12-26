#pragma once

#include <array>
#include <cstddef>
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

// Neutral/functional colours, reused across world, HUD and every vehicle's trim/glass/lights.
inline constexpr Rgba kBlack{12, 12, 14, 255};               // letterbox border, tyres
inline constexpr Rgba kAsphalt{58, 58, 64, 255};             // road base
inline constexpr Rgba kAsphaltGrain{50, 50, 56, 255};        // road grain, worn patches, cracks
inline constexpr Rgba kAsphaltLight{67, 67, 73, 255};        // road grain
inline constexpr Rgba kGrass{40, 53, 42, 255};               // around a smaller-than-field level
inline constexpr Rgba kGrassDark{34, 45, 36, 255};
inline constexpr Rgba kGrassLight{54, 71, 52, 255};
inline constexpr Rgba kFieldSurround{24, 24, 32, 255};       // HUD bar, panels
inline constexpr Rgba kWallTop{152, 152, 160, 255};          // top face of walls
inline constexpr Rgba kWallLight{186, 186, 192, 255};        // lit wall edge, kerb
inline constexpr Rgba kWallEdge{38, 38, 44, 255};            // dark wall edge, shadows, exit stripe dark half
inline constexpr Rgba kTrim{112, 112, 120, 255};             // seams, secondary text
inline constexpr Rgba kLinePaint{168, 168, 164, 255};        // parking lines
inline constexpr Rgba kGlass{127, 166, 191, 255};
inline constexpr Rgba kGlassDark{44, 59, 76, 255};
inline constexpr Rgba kGlassLight{196, 223, 236, 255};
inline constexpr Rgba kWhite{235, 235, 230, 255};            // text, reversing light, player outline
inline constexpr Rgba kHeadlight{244, 239, 208, 255};
inline constexpr Rgba kTailDim{140, 42, 42, 255};            // tail light, off
inline constexpr Rgba kTailBright{235, 70, 70, 255};         // brake light; HUD over-par/penalty/flash text
inline constexpr Rgba kFlashYellow{255, 210, 60, 255};       // hit flash, stars, sparks, start marker
inline constexpr Rgba kExitTint{26, 58, 42, 255};            // exit zone ground
inline constexpr Rgba kExitStripe{34, 76, 54, 255};          // exit zone hatching
inline constexpr Rgba kCargo{194, 194, 192, 255};            // cargo box of the truck
inline constexpr Rgba kCargoSeam{141, 141, 144, 255};
inline constexpr Rgba kCargoLight{220, 220, 216, 255};

// The paint of one car. The parked cars (indexed by ParkedCar::color, see core/level.hpp) are
// muted on purpose, so that the player's car is the only vivid thing on the lot.
struct CarColor {
    Rgba body;
    Rgba dark;
    Rgba shade;
    Rgba light;
};

inline constexpr std::array<CarColor, 6> kCarColors = {{
    {{168, 72, 63, 255}, {92, 39, 35, 255}, {130, 56, 49, 255}, {201, 108, 94, 255}},       // brick red
    {{181, 138, 90, 255}, {100, 73, 46, 255}, {141, 106, 68, 255}, {211, 173, 124, 255}},   // sand
    {{169, 173, 179, 255}, {91, 95, 102, 255}, {130, 134, 141, 255}, {205, 209, 214, 255}}, // silver
    {{92, 127, 94, 255}, {47, 69, 50, 255}, {70, 98, 72, 255}, {127, 163, 129, 255}},       // sage green
    {{79, 111, 154, 255}, {41, 60, 87, 255}, {60, 86, 121, 255}, {118, 149, 189, 255}},     // steel blue
    {{122, 95, 134, 255}, {66, 50, 74, 255}, {94, 73, 104, 255}, {155, 128, 168, 255}},     // plum
}};

inline constexpr CarColor kPlayerColor{
    {34, 201, 214, 255}, {11, 95, 107, 255}, {23, 148, 161, 255}, {127, 240, 245, 255}};
inline constexpr Rgba kPlayerStripe{242, 251, 251, 255};

// Every opaque colour used anywhere, for the size and duplicate check in tests/test_sprites.cpp.
// Keep this in sync when adding a colour above.
inline constexpr int kMaxPaletteSize = 64;
inline constexpr auto kPalette = [] {
    constexpr std::array kShared = {
        kBlack, kAsphalt, kAsphaltGrain, kAsphaltLight, kGrass, kGrassDark, kGrassLight, kFieldSurround,
        kWallTop, kWallLight, kWallEdge, kTrim, kLinePaint, kGlass, kGlassDark, kGlassLight, kWhite,
        kHeadlight, kTailDim, kTailBright, kFlashYellow, kExitTint, kExitStripe, kCargo, kCargoSeam,
        kCargoLight, kPlayerColor.body, kPlayerColor.dark, kPlayerColor.shade, kPlayerColor.light, kPlayerStripe,
    };
    std::array<Rgba, kShared.size() + kCarColors.size() * 4> all{};
    std::size_t n = 0;
    for (const Rgba& c : kShared) all[n++] = c;
    for (const CarColor& c : kCarColors) {
        all[n++] = c.body;
        all[n++] = c.dark;
        all[n++] = c.shade;
        all[n++] = c.light;
    }
    return all;
}();

}  // namespace gridlock::render
