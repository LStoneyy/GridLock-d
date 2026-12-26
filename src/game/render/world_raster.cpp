#include "game/render/world_raster.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

#include "core/collision.hpp"

namespace gridlock::render {

namespace {

constexpr double kPi = 3.14159265358979323846;
// World-space direction all shadows (static ones and the player's) are cast in.
constexpr Vec2 kShadowOffset{2.0, 2.0};

Obb translated(const Obb& box, Vec2 offset) {
    Obb result = box;
    result.center = box.center + offset;
    return result;
}

// Cheap deterministic per-pixel hash (no RNG, see bakeStaticWorld's grain), splitmix-style.
std::uint32_t pixelHash(int x, int y) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

std::size_t groundIndex(int x, int y) {
    return static_cast<std::size_t>(y) * kFieldBufferWidth + static_cast<std::size_t>(x);
}

void markNotGround(BakedWorld& baked, const Obb& box) {
    forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, box,
                   [&](int x, int y, Vec2) { baked.ground[groundIndex(x, y)] = false; });
}

// A lit top face with a 1px dark edge exactly on the wall's collision box.
void drawWall(BakedWorld& baked, const Obb& box) {
    filledOrientedBox(baked.pixels, box, kWallEdge);
    Obb top = box;
    top.half = Vec2{std::max(0.0, box.half.x - 1.0), std::max(0.0, box.half.y - 1.0)};
    filledOrientedBox(baked.pixels, top, kWallTop);
    markNotGround(baked, box);
}

// A car's box the way it is drawn: 5 degree steps and whole pixels, see specs/07-pixel-art.md.
Obb snappedBox(const Pose& pose, VehicleDimensions dims, Vec2 offset) {
    const double angle = snapAngle(pose.angle);
    return Obb{snapCentre(pose.pos + offset, angle, dims), Vec2{dims.length / 2.0, dims.width / 2.0}, angle};
}

// The parked cars plus the start pose, all as boxes in level coordinates.
std::vector<Obb> parkingBays(const Level& level) {
    std::vector<Obb> bays;
    for (const ParkedCar& car : level.cars) {
        const VehicleDimensions dims = dimensionsOf(car.type);
        bays.push_back(Obb{car.pose.pos, Vec2{dims.length / 2.0, dims.width / 2.0}, car.pose.angle});
    }
    const VehicleDimensions player = dimensionsOf(VehicleType::Sedan);
    bays.push_back(Obb{level.start.pos, Vec2{player.length / 2.0, player.width / 2.0}, level.start.angle});
    return bays;
}

bool parallel(double a, double b) {
    return std::fabs(std::sin(a - b)) < 0.035;  // about 2 degrees, either way round
}

// Decorative bay lines, derived from how the cars stand: one line halfway between two
// neighbours, and one at each end of a row. A car without a parallel neighbour (parked badly or
// on its own) gets none.
std::vector<Obb> parkingLines(const Level& level) {
    constexpr double kMaxSideGap = 20.0;  // px between two cars side by side
    constexpr double kMaxEndGap = 14.0;   // px between two cars nose to tail
    constexpr double kLineOverhang = 2.0;
    const std::vector<Obb> bays = parkingBays(level);
    std::vector<Obb> lines;

    for (std::size_t i = 0; i < bays.size(); ++i) {
        const Obb& bay = bays[i];
        const Vec2 along = Vec2{1.0, 0.0}.rotated(bay.angle);
        const Vec2 across = Vec2{0.0, 1.0}.rotated(bay.angle);

        // Nearest neighbour: [0] side by side, [1] nose to tail; [0]/[1] per direction.
        constexpr double kNone = std::numeric_limits<double>::infinity();
        double gap[2][2] = {{kNone, kNone}, {kNone, kNone}};
        Vec2 toNeighbour[2][2];
        for (std::size_t j = 0; j < bays.size(); ++j) {
            if (j == i || !parallel(bay.angle, bays[j].angle)) continue;
            const Vec2 delta = bays[j].center - bay.center;
            const double dx = delta.dot(along);
            const double dy = delta.dot(across);
            const double endGap = std::fabs(dx) - bay.half.x - bays[j].half.x;
            const double sideGap = std::fabs(dy) - bay.half.y - bays[j].half.y;
            const bool beside = sideGap > 0.0 && sideGap < kMaxSideGap && std::fabs(dx) <= std::fabs(dy) + 1.0;
            const bool behind = endGap > 0.0 && endGap < kMaxEndGap && std::fabs(dy) < 4.0;
            if (!beside && !behind) continue;
            const int kind = beside ? 0 : 1;
            const int side = (beside ? dy : dx) > 0.0 ? 1 : 0;
            const double distance = beside ? sideGap : endGap;
            if (distance < gap[kind][side]) {
                gap[kind][side] = distance;
                toNeighbour[kind][side] = delta;
            }
        }

        for (int kind = 0; kind < 2; ++kind) {
            const bool any = gap[kind][0] < kNone || gap[kind][1] < kNone;
            if (!any) continue;
            for (int side = 0; side < 2; ++side) {
                // At the end of a row, mirror the distance to the neighbour on the other side.
                const bool neighbour = gap[kind][side] < kNone;
                const Vec2 delta = neighbour ? toNeighbour[kind][side] : toNeighbour[kind][1 - side] * -1.0;
                Obb line;
                line.center = bay.center + delta * 0.5;
                line.angle = snapAngle(kind == 0 ? bay.angle : bay.angle + kPi / 2.0);
                line.half = Vec2{(kind == 0 ? bay.half.x : bay.half.y) + kLineOverhang, 0.5};
                lines.push_back(line);
            }
        }
    }

    // Drop lines that would run through a car or wall, or right next to another line.
    std::vector<Obb> obstacles = bays;
    obstacles.insert(obstacles.end(), level.walls.begin(), level.walls.end());
    std::vector<Obb> kept;
    for (const Obb& line : lines) {
        const bool blocked = std::any_of(obstacles.begin(), obstacles.end(),
                                         [&](const Obb& o) { return intersect(line, o).overlap; });
        const bool duplicate = std::any_of(kept.begin(), kept.end(), [&](const Obb& other) {
            return parallel(line.angle, other.angle) && (other.center - line.center).length() < 4.0;
        });
        if (!blocked && !duplicate) kept.push_back(line);
    }
    return kept;
}

// Striped border (alternating light and dark) along the inside edge of the exit zone, readable
// without colour.
void drawExitBorder(Raster& dest, const Obb& exit) {
    constexpr double kThickness = 2.0;
    constexpr double kDash = 3.0;
    forEachPixelIn(dest.width(), dest.height(), exit, [&](int x, int y, Vec2 local) {
        const bool onShortSide = exit.half.x - std::fabs(local.x) < kThickness;
        const bool onLongSide = exit.half.y - std::fabs(local.y) < kThickness;
        if (!onShortSide && !onLongSide) return;
        const double along = onShortSide ? local.y : local.x;
        const bool light = static_cast<long long>(std::floor(along / kDash)) % 2 == 0;
        dest.set(x, y, light ? kWhite : kWallEdge);
    });
}

}  // namespace

Vec2 fieldOffsetInBuffer(const Level& level) {
    return Vec2{
        std::floor((kFieldBufferWidth - level.size.x) / 2.0),
        std::floor((kFieldBufferHeight - level.size.y) / 2.0),
    };
}

BakedWorld bakeStaticWorld(const Level& level) {
    BakedWorld baked;
    baked.pixels.fill(kFieldSurround);

    const Vec2 offset = fieldOffsetInBuffer(level);
    const Obb field{offset + level.size * 0.5, level.size * 0.5, 0.0};

    forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, field, [&](int x, int y, Vec2) {
        baked.pixels.set(x, y, pixelHash(x, y) % 7 == 0 ? kAsphaltGrain : kAsphalt);
        baked.ground[groundIndex(x, y)] = true;
    });

    // A light 1px kerb just outside the level wherever it is smaller than the buffer: this is
    // the boundary the car bumps into.
    Obb kerb = field;
    kerb.half = field.half + Vec2{1.0, 1.0};
    forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, kerb, [&](int x, int y, Vec2) {
        if (!baked.ground[groundIndex(x, y)]) baked.pixels.set(x, y, kTrim);
    });

    const Obb exit = translated(level.exit, offset);
    filledOrientedBox(baked.pixels, exit, kExitTint);
    drawExitBorder(baked.pixels, exit);

    // All shadows first, so that no shadow ever falls onto a wall or another car.
    const auto castShadow = [&](const Obb& box) {
        forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, translated(box, kShadowOffset), [&](int x, int y, Vec2) {
            if (baked.ground[groundIndex(x, y)]) baked.pixels.set(x, y, kWallEdge);
        });
    };
    for (const Obb& wall : level.walls) {
        castShadow(translated(wall, offset));
    }
    for (const ParkedCar& car : level.cars) {
        castShadow(snappedBox(car.pose, dimensionsOf(car.type), offset));
    }

    for (Obb line : parkingLines(level)) {
        // An extent of 1px across: snapCentre puts it on a pixel row, so it stays 1px wide.
        line.center = snapCentre(line.center + offset, line.angle, VehicleDimensions{line.half.x * 2.0, 1.0});
        filledOrientedBox(baked.pixels, line, kTrim);
    }

    for (const Obb& wall : level.walls) {
        drawWall(baked, translated(wall, offset));
    }
    for (const ParkedCar& car : level.cars) {
        const Obb box = snappedBox(car.pose, dimensionsOf(car.type), offset);
        drawSprite(baked.pixels, buildParkedCarRaster(car.type, car.color), box.center, box.angle);
        markNotGround(baked, box);
    }

    return baked;
}

namespace {

// Three chevrons pointing into the exit; they light up one after the other.
void drawExitArrow(Raster& frame, const Obb& exit, Vec2 fieldCentre, double animTimeSeconds) {
    static const std::vector<std::string> kChevron = {
        "PP...", ".PP..", "..PP.", "...PP", "..PP.", ".PP..", "PP...",
    };
    constexpr double kStepsPerSecondShown = 2.5;
    constexpr double kSpacing = 7.0;

    // Along whichever axis of the exit box leads away from the middle of the level.
    const Vec2 axisX = Vec2{1.0, 0.0}.rotated(exit.angle);
    const Vec2 axisY = Vec2{0.0, 1.0}.rotated(exit.angle);
    const Vec2 away = exit.center - fieldCentre;
    const bool alongX = std::fabs(away.dot(axisX)) >= std::fabs(away.dot(axisY));
    const Vec2 axis = alongX ? axisX : axisY;
    const Vec2 dir = away.dot(axis) < 0.0 ? axis * -1.0 : axis;
    const double angle = snapAngle(std::atan2(dir.y, dir.x));

    const int lit = static_cast<int>(std::floor(animTimeSeconds * kStepsPerSecondShown)) % 3;
    for (int i = 0; i < 3; ++i) {
        RoleColors colors{};
        colors.roofPattern = i == lit ? kWhite : kTrim;
        const Vec2 centre = snapCentre(exit.center + dir * ((i - 1) * kSpacing), angle, VehicleDimensions{5.0, 7.0});
        drawSprite(frame, rasterFromGrid(kChevron, colors), centre, angle);
    }
}

}  // namespace

void drawFrame(Raster& frame, const BakedWorld& baked, const Level& level, double animTimeSeconds,
               const CarVisual& visual, const SparkSystem& sparks) {
    const Vec2 offset = fieldOffsetInBuffer(level);
    drawExitArrow(frame, translated(level.exit, offset), offset + level.size * 0.5, animTimeSeconds);

    const Obb car = snappedBox(visual.pose, dimensionsOf(VehicleType::Sedan), offset);
    forEachPixelIn(frame.width(), frame.height(), translated(car, kShadowOffset), [&](int x, int y, Vec2) {
        if (baked.ground[groundIndex(x, y)]) frame.set(x, y, kWallEdge);
    });
    drawSprite(frame, buildPlayerCarRaster(visual), car.center, car.angle);

    drawSparks(frame, sparks, offset);
}

}  // namespace gridlock::render
