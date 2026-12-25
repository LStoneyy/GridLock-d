#include "game/render/world.hpp"

#include <array>
#include <cmath>
#include <cstddef>

#include <raylib.h>

#include "core/viewport.hpp"

namespace gridlock::render {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kPlayfieldHeight = kCanvasHeight - kPlayfieldOffsetY;

// Placeholder palette for parked cars, indexed by ParkedCar::color (0-5).
constexpr std::array<Color, 6> kCarColors = {MAROON, ORANGE, GOLD, LIME, VIOLET, PINK};

Obb translated(const Obb& box, const Vec2& offset) {
    Obb result = box;
    result.center = box.center + offset;
    return result;
}

// Draws one oriented box as a plain rotated rectangle placeholder, in canvas pixel
// coordinates (callers translate playfield-local coordinates into place first).
void drawObb(const Obb& box, Color color) {
    const Rectangle rec{
        static_cast<float>(box.center.x),
        static_cast<float>(box.center.y),
        static_cast<float>(box.half.x * 2.0),
        static_cast<float>(box.half.y * 2.0),
    };
    const Vector2 origin{static_cast<float>(box.half.x), static_cast<float>(box.half.y)};
    const float rotationDeg = static_cast<float>(box.angle * 180.0 / kPi);
    DrawRectanglePro(rec, origin, rotationDeg, color);
}

// Draws a front ("windscreen") stripe across the front third of box, so the car's heading
// reads clearly even for a plain placeholder rectangle.
void drawFrontStripe(const Obb& box, Color color) {
    const Vec2 heading = Vec2{1.0, 0.0}.rotated(box.angle);
    Obb stripe = box;
    stripe.half.x = box.half.x / 3.0;
    stripe.center = box.center + heading * (box.half.x - stripe.half.x);
    drawObb(stripe, color);
}

}  // namespace

Vec2 fieldOffset(const Level& level) {
    return Vec2{
        std::floor((kCanvasWidth - level.size.x) / 2.0),
        std::floor(kPlayfieldOffsetY + (kPlayfieldHeight - level.size.y) / 2.0),
    };
}

void drawWorld(const Level& level, const Obb& carBox) {
    const Vec2 offset = fieldOffset(level);

    DrawRectangle(static_cast<int>(offset.x), static_cast<int>(offset.y), static_cast<int>(level.size.x),
                  static_cast<int>(level.size.y), DARKGRAY);

    // Exit zone: a green placeholder, drawn below the cars and walls.
    drawObb(translated(level.exit, offset), Color{0, 180, 0, 160});

    for (const Obb& wall : level.walls) {
        drawObb(translated(wall, offset), LIGHTGRAY);
    }
    for (const ParkedCar& car : level.cars) {
        const VehicleDimensions dims = dimensionsOf(car.type);
        const Obb box{car.pose.pos, Vec2{dims.length / 2.0, dims.width / 2.0}, car.pose.angle};
        const Color color = kCarColors[static_cast<std::size_t>(car.color) % kCarColors.size()];
        drawObb(translated(box, offset), color);
    }

    drawObb(translated(carBox, offset), SKYBLUE);
    drawFrontStripe(translated(carBox, offset), RAYWHITE);
}

}  // namespace gridlock::render
