#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

#include <doctest/doctest.h>

#include "core/math.hpp"
#include "core/vehicle.hpp"
#include "core/viewport.hpp"
#include "game/render/effects.hpp"
#include "game/render/palette.hpp"
#include "game/render/raster.hpp"
#include "game/render/sprites.hpp"
#include "game/render/world_raster.hpp"

using namespace gridlock;
using namespace gridlock::render;

namespace {

constexpr double kPi = 3.14159265358979323846;

bool isPaletteColor(Rgba c) {
    return std::any_of(kPalette.begin(), kPalette.end(), [&](Rgba p) { return p == c; });
}

Level makeTinyLevel() {
    Level level;
    level.id = "999-test";
    level.number = 999;
    level.name = "Test";
    level.size = Vec2{80.0, 60.0};
    level.parTime = 10.0;
    level.start = Pose{Vec2{10.0, 10.0}, 0.0};
    level.exit = Obb{Vec2{70.0, 30.0}, Vec2{14.0, 10.0}, 0.0};
    ParkedCar car;
    car.type = VehicleType::Sedan;
    car.pose = Pose{Vec2{40.0, 15.0}, kPi / 2.0};
    car.color = 2;
    level.cars.push_back(car);
    level.walls.push_back(Obb{Vec2{40.0, 50.0}, Vec2{10.0, 3.0}, 0.0});
    return level;
}

}  // namespace

TEST_CASE("every vehicle type's grid matches dimensionsOf exactly") {
    for (VehicleType type : {VehicleType::Compact, VehicleType::Sedan, VehicleType::Van, VehicleType::Truck}) {
        const VehicleDimensions dims = dimensionsOf(type);
        const std::vector<std::string>& grid = gridFor(type);
        CHECK(static_cast<int>(grid.size()) == static_cast<int>(dims.width) * kPixelsPerUnit);
        for (const std::string& row : grid) {
            CHECK(static_cast<int>(row.size()) == static_cast<int>(dims.length) * kPixelsPerUnit);
        }
    }
}

TEST_CASE("the player's grid matches the Sedan's dimensions") {
    const VehicleDimensions dims = dimensionsOf(VehicleType::Sedan);
    const std::vector<std::string>& grid = playerGrid();
    CHECK(static_cast<int>(grid.size()) == static_cast<int>(dims.width) * kPixelsPerUnit);
    for (const std::string& row : grid) {
        CHECK(static_cast<int>(row.size()) == static_cast<int>(dims.length) * kPixelsPerUnit);
    }
}

TEST_CASE("every char in every grid (including the player's) is a defined sprite char") {
    std::vector<const std::vector<std::string>*> grids = {&gridFor(VehicleType::Compact), &gridFor(VehicleType::Sedan),
                                                            &gridFor(VehicleType::Van), &gridFor(VehicleType::Truck),
                                                            &playerGrid()};
    for (const auto* grid : grids) {
        for (const std::string& row : *grid) {
            for (char c : row) {
                CHECK(isSpriteChar(c));
            }
        }
    }
}

TEST_CASE("snapAngle rounds to the nearest 2.5 degree step") {
    auto deg = [](double radians) { return radians * 180.0 / kPi; };
    CHECK(snapAngle(0.0) == doctest::Approx(0.0));
    CHECK(deg(snapAngle(1.2 * kPi / 180.0)) == doctest::Approx(0.0));
    CHECK(deg(snapAngle(1.3 * kPi / 180.0)) == doctest::Approx(2.5));
    CHECK(deg(snapAngle(359.0 * kPi / 180.0)) == doctest::Approx(0.0));
    CHECK(deg(snapAngle(-1.2 * kPi / 180.0)) == doctest::Approx(0.0));
    CHECK(deg(snapAngle(-1.3 * kPi / 180.0)) == doctest::Approx(-2.5));
    CHECK(deg(snapAngle(-359.0 * kPi / 180.0)) == doctest::Approx(0.0));
}

TEST_CASE("palette stays within its limit and has no duplicates") {
    CHECK(static_cast<int>(kPalette.size()) <= kMaxPaletteSize);
    std::set<std::array<std::uint8_t, 4>> seen;
    for (Rgba c : kPalette) {
        const std::array<std::uint8_t, 4> key{c.r, c.g, c.b, c.a};
        CHECK(seen.insert(key).second);  // fails (second == false) on a duplicate
    }
}

TEST_CASE("the player's colour is none of the six parked-car colours") {
    for (const CarColor& car : kCarColors) {
        for (const Rgba own : {kPlayerColor.body, kPlayerColor.dark, kPlayerColor.shade, kPlayerColor.light}) {
            for (const Rgba other : {car.body, car.dark, car.shade, car.light}) CHECK_FALSE(own == other);
        }
    }
}

TEST_CASE("a sprite drawn at 0/90/180/270 degrees covers exactly its length x width bounding pixels") {
    // The mixed case is what the real cars use (compact 20x11, van 28x13).
    struct Case {
        int length;
        int width;
    };
    for (const Case c : {Case{11, 7}, Case{10, 8}, Case{20, 11}}) {
        const Raster sprite(c.length, c.width, kWhite);
        for (const double angleDeg : {0.0, 90.0, 180.0, 270.0}) {
            const double angle = angleDeg * kPi / 180.0;
            const VehicleDimensions dims{static_cast<double>(c.length), static_cast<double>(c.width)};
            const Vec2 centre = snapCentre(Vec2{50.0, 50.0}, angle, dims);
            Raster dest(100, 100);
            drawSprite(dest, sprite, centre, angle);

            int minX = dest.width(), maxX = -1, minY = dest.height(), maxY = -1, count = 0;
            for (int y = 0; y < dest.height(); ++y) {
                for (int x = 0; x < dest.width(); ++x) {
                    if (dest.get(x, y).a != 0) {
                        minX = std::min(minX, x);
                        maxX = std::max(maxX, x);
                        minY = std::min(minY, y);
                        maxY = std::max(maxY, y);
                        ++count;
                    }
                }
            }
            const bool swapped = std::fmod(angleDeg, 180.0) == 90.0;
            const int expectedW = swapped ? c.width : c.length;
            const int expectedH = swapped ? c.length : c.width;
            CAPTURE(c.length);
            CAPTURE(c.width);
            CAPTURE(angleDeg);
            CHECK(maxX - minX + 1 == expectedW);
            CHECK(maxY - minY + 1 == expectedH);
            CHECK(count == expectedW * expectedH);
        }
    }
}

TEST_CASE("every opaque pixel of a rasterised rotated sprite is a palette colour") {
    const Raster sprite = buildParkedCarRaster(VehicleType::Sedan, 1);
    Raster dest(60, 40);
    drawSprite(dest, sprite, Vec2{30.0, 20.0}, 37.0 * kPi / 180.0);
    for (int y = 0; y < dest.height(); ++y) {
        for (int x = 0; x < dest.width(); ++x) {
            const Rgba c = dest.get(x, y);
            if (c.a != 0) CHECK(isPaletteColor(c));
        }
    }
}

TEST_CASE("SparkSystem caps particle count and expires them after their lifetime") {
    SparkSystem sparks;
    sparks.spawn(Vec2{0.0, 0.0}, 0);
    sparks.spawn(Vec2{0.0, 0.0}, 1);
    sparks.spawn(Vec2{0.0, 0.0}, 2);
    sparks.spawn(Vec2{0.0, 0.0}, 3);
    CHECK(static_cast<int>(sparks.sparks().size()) <= kMaxSparks);

    sparks.update(kSparkLifetime * 2.0);
    CHECK(sparks.sparks().empty());
}

TEST_CASE("SparkSystem never exceeds kMaxSparks alive at once") {
    SparkSystem sparks;
    for (int i = 0; i < 10; ++i) {
        sparks.spawn(Vec2{0.0, 0.0}, i);
        CHECK(static_cast<int>(sparks.sparks().size()) <= kMaxSparks);
    }
}

TEST_CASE("baking the same level twice gives pixel-identical output, all palette colours") {
    const Level level = makeTinyLevel();
    const BakedWorld a = bakeStaticWorld(level);
    const BakedWorld b = bakeStaticWorld(level);

    REQUIRE(a.pixels.width() == b.pixels.width());
    REQUIRE(a.pixels.height() == b.pixels.height());
    CHECK(a.pixels.pixels() == b.pixels.pixels());
    CHECK(a.ground == b.ground);

    for (int y = 0; y < a.pixels.height(); ++y) {
        for (int x = 0; x < a.pixels.width(); ++x) {
            CHECK(isPaletteColor(a.pixels.get(x, y)));
        }
    }
}

TEST_CASE("drawFrame keeps every opaque pixel a palette colour") {
    const Level level = makeTinyLevel();
    const BakedWorld baked = bakeStaticWorld(level);
    Raster frame = baked.pixels;
    SparkSystem sparks;
    sparks.spawn(Vec2{20.0, 20.0}, 0);
    CarVisual visual;
    visual.pose = Pose{Vec2{15.0, 10.0}, 0.3};
    visual.steer = 0.4;
    visual.waiting = true;
    drawFrame(frame, baked, level, 1.2, visual, sparks);
    for (int y = 0; y < frame.height(); ++y) {
        for (int x = 0; x < frame.width(); ++x) {
            CHECK(isPaletteColor(frame.get(x, y)));
        }
    }
}

TEST_CASE("a parked car is drawn whole and undistorted, whatever its position and tiny tilt") {
    Level level = makeTinyLevel();
    level.cars[0].type = VehicleType::Compact;  // odd width in level units
    level.cars[0].pose = Pose{Vec2{40.3, 15.2}, 90.8 * kPi / 180.0};
    const BakedWorld baked = bakeStaticWorld(level);

    const Raster sprite = buildParkedCarRaster(VehicleType::Compact, 2);
    int expected = 0;
    for (int y = 0; y < sprite.height(); ++y) {
        for (int x = 0; x < sprite.width(); ++x) expected += sprite.get(x, y) == kCarColors[2].body ? 1 : 0;
    }
    int drawn = 0;
    for (int y = 0; y < baked.pixels.height(); ++y) {
        for (int x = 0; x < baked.pixels.width(); ++x) drawn += baked.pixels.get(x, y) == kCarColors[2].body ? 1 : 0;
    }
    CHECK(drawn == expected);
}

TEST_CASE("the player's car shows steering, braking and reversing") {
    CarVisual visual;
    const Raster idle = buildPlayerCarRaster(visual);
    const auto count = [](const Raster& r, Rgba c) {
        return std::count_if(r.pixels().begin(), r.pixels().end(), [&](Rgba p) { return p == c; });
    };
    CHECK(count(idle, kTailBright) == 0);

    visual.braking = true;
    visual.reversing = true;  // braking while rolling backwards: both kinds of light are on
    const Raster lit = buildPlayerCarRaster(visual);
    CHECK(count(lit, kTailBright) > 0);
    CHECK(count(lit, kWhite) > count(idle, kWhite));

    visual = CarVisual{};
    visual.steer = 35.0 * kPi / 180.0;
    CHECK(buildPlayerCarRaster(visual).pixels() != idle.pixels());
}

TEST_CASE("the player's car stands out by brightness, not only by colour") {
    const Level level = makeTinyLevel();
    const BakedWorld baked = bakeStaticWorld(level);
    CarVisual visual;
    visual.pose = Pose{Vec2{20.0, 40.0}, 0.0};
    Raster driving = baked.pixels;
    drawFrame(driving, baked, level, 0.0, visual, SparkSystem{});

    // Going outwards from the middle of each side, the first pixel off the car is the outline.
    const Vec2 centre = visual.pose.pos * kPixelsPerUnit + fieldOffsetInBuffer(level);
    const int x = static_cast<int>(centre.x);
    const int y = static_cast<int>(centre.y);
    CHECK(driving.get(x - 25, y) == kWhite);
    CHECK(driving.get(x + 24, y) == kWhite);

    // The marker is only there until the player drives off.
    const auto yellow = [](const Raster& r) {
        return std::count_if(r.pixels().begin(), r.pixels().end(), [](Rgba p) { return p == kFlashYellow; });
    };
    CHECK(yellow(driving) == 0);
    visual.waiting = true;
    Raster waiting = baked.pixels;
    drawFrame(waiting, baked, level, 0.0, visual, SparkSystem{});
    CHECK(yellow(waiting) > 50);
}
