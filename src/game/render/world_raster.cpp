#include "game/render/world_raster.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

#include "core/collision.hpp"
#include "core/viewport.hpp"

namespace gridlock::render {

namespace {

constexpr double kPi = 3.14159265358979323846;
// World-space direction all shadows (static ones and the player's) are cast in.
constexpr Vec2 kShadowOffset{3.0, 3.0};

Obb translated(const Obb& box, Vec2 offset) {
    Obb result = box;
    result.center = box.center + offset;
    return result;
}

// Level units to buffer pixels.
Obb toPixels(const Obb& box, Vec2 offset) {
    return Obb{box.center * kPixelsPerUnit + offset, box.half * kPixelsPerUnit, box.angle};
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

// A wall in top view: dark edge exactly on its collision box, lit upper and left rim, seams.
void drawWall(BakedWorld& baked, const Obb& box) {
    constexpr double kSeamSpacing = 32.0;
    const bool alongX = box.half.x >= box.half.y;
    forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, box, [&](int x, int y, Vec2 local) {
        baked.ground[groundIndex(x, y)] = false;
        const double fromLeft = local.x + box.half.x;
        const double fromTop = local.y + box.half.y;
        const double toEdge = std::min({fromLeft, fromTop, box.half.x - local.x, box.half.y - local.y});
        const double along = alongX ? fromLeft : fromTop;
        const double seam = std::fmod(along, kSeamSpacing);
        Rgba color = kWallTop;
        if (toEdge < 1.0) {
            color = kWallEdge;
        } else if (fromLeft < 2.0 || fromTop < 2.0) {
            color = kWallLight;
        } else if (along > kSeamSpacing / 2.0 && seam < 1.0) {
            color = kTrim;
        }
        baked.pixels.set(x, y, color);
    });
}

// Where and at what angle a car is drawn, in buffer pixels, see specs/07-pixel-art.md.
Obb snappedBox(const Pose& pose, VehicleDimensions dims, Vec2 offset) {
    const VehicleDimensions extent{dims.length * kPixelsPerUnit, dims.width * kPixelsPerUnit};
    const double angle = snapAngle(pose.angle);
    return Obb{snapCentre(pose.pos * kPixelsPerUnit + offset, angle, extent),
               Vec2{extent.length / 2.0, extent.width / 2.0}, angle};
}

// The shadow of anything drawn as a sprite: its silhouette, shifted, on the ground only.
void castSpriteShadow(Raster& dest, const std::vector<bool>& ground, const Raster& sprite, const Obb& box) {
    Raster mask(dest.width(), dest.height());
    drawSprite(mask, sprite, box.center + kShadowOffset, box.angle);
    Obb reach = box;
    reach.center = box.center + kShadowOffset;
    reach.half = Vec2{sprite.width() / 2.0 + 1.0, sprite.height() / 2.0 + 1.0};
    forEachPixelIn(dest.width(), dest.height(), reach, [&](int x, int y, Vec2) {
        if (mask.get(x, y).a != 0 && ground[groundIndex(x, y)]) dest.set(x, y, kWallEdge);
    });
}

// Asphalt with fine grain, a few worn patches and cracks; depends on the pixel position only.
Rgba asphaltAt(int x, int y) {
    constexpr int kPatch = 48;
    // Smooth noise between hashed patch corners, so that patches have no visible grid.
    const auto corner = [](int cx, int cy) { return (pixelHash(cx + 977, cy + 331) % 1000) / 1000.0; };
    const double fx = static_cast<double>(x % kPatch) / kPatch;
    const double fy = static_cast<double>(y % kPatch) / kPatch;
    const int cx = x / kPatch;
    const int cy = y / kPatch;
    const double top = corner(cx, cy) * (1 - fx) + corner(cx + 1, cy) * fx;
    const double bottom = corner(cx, cy + 1) * (1 - fx) + corner(cx + 1, cy + 1) * fx;
    const double worn = top * (1 - fy) + bottom * fy;

    const std::uint32_t h = pixelHash(x, y) % 100;
    if (h < (worn > 0.66 ? 34u : 9u)) return kAsphaltGrain;
    return h > (worn < 0.36 ? 89u : 96u) ? kAsphaltLight : kAsphalt;
}

void drawCracks(BakedWorld& baked, const Obb& field) {
    constexpr int kCracks = 7;
    for (int i = 0; i < kCracks; ++i) {
        const auto roll = [&](int salt, int range) {
            return static_cast<int>(pixelHash(i * 131 + salt, static_cast<int>(field.half.x) + salt * 17) %
                                    static_cast<std::uint32_t>(range));
        };
        int x = static_cast<int>(field.center.x - field.half.x) + roll(1, static_cast<int>(field.half.x * 2.0));
        int y = static_cast<int>(field.center.y - field.half.y) + roll(2, static_cast<int>(field.half.y * 2.0));
        const int length = 18 + roll(3, 34);
        const int stepY = roll(4, 2) == 0 ? 1 : -1;
        for (int s = 0; s < length; ++s) {
            if (x < 0 || y < 0 || x >= kFieldBufferWidth || y >= kFieldBufferHeight) break;
            if (baked.ground[groundIndex(x, y)]) baked.pixels.set(x, y, kWallEdge);
            const std::uint32_t turn = pixelHash(x + s, y + i) % 5;
            if (turn < 4) ++x;
            if (turn > 2) y += stepY;
        }
    }
}

// The calm area around a level that is smaller than the buffer.
Rgba grassAt(int x, int y) {
    const std::uint32_t h = pixelHash(x, y) % 40;
    // A blade is two pixels high: the lower one repeats the decision of the pixel above it.
    if (h == 0 || pixelHash(x, y - 1) % 40 == 0) return kGrassLight;
    return h < 7 ? kGrassDark : kGrass;
}

// 5x7 letters, only the ones painted onto the playfield.
const std::vector<std::string>& letter(char c) {
    static const std::vector<std::string> kE = {"PPPPP", "P....", "P....", "PPPP.", "P....", "P....", "PPPPP"};
    static const std::vector<std::string> kI = {"PPPPP", "..P..", "..P..", "..P..", "..P..", "..P..", "PPPPP"};
    static const std::vector<std::string> kO = {".PPP.", "P...P", "P...P", "P...P", "P...P", "P...P", ".PPP."};
    static const std::vector<std::string> kT = {"PPPPP", "..P..", "..P..", "..P..", "..P..", "..P..", "..P.."};
    static const std::vector<std::string> kU = {"P...P", "P...P", "P...P", "P...P", "P...P", "P...P", ".PPP."};
    static const std::vector<std::string> kX = {"P...P", "P...P", ".P.P.", "..P..", ".P.P.", "P...P", "P...P"};
    static const std::vector<std::string> kY = {"P...P", "P...P", ".P.P.", "..P..", "..P..", "..P..", "..P.."};
    switch (c) {
        case 'E': return kE;
        case 'I': return kI;
        case 'O': return kO;
        case 'T': return kT;
        case 'U': return kU;
        case 'X': return kX;
        default: return kY;
    }
}

constexpr int kTextScale = 2;
constexpr int kTextHeight = 7 * kTextScale;

int textWidth(const std::string& text) { return (static_cast<int>(text.size()) * 6 - 1) * kTextScale; }

void drawText(Raster& dest, const std::string& text, int x0, int y0, Rgba color) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        const std::vector<std::string>& glyph = letter(text[i]);
        for (int y = 0; y < kTextHeight; ++y) {
            for (int x = 0; x < 5 * kTextScale; ++x) {
                if (glyph[static_cast<std::size_t>(y / kTextScale)][static_cast<std::size_t>(x / kTextScale)] != 'P') continue;
                dest.set(x0 + static_cast<int>(i) * 6 * kTextScale + x, y0 + y, color);
            }
        }
    }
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
    constexpr double kThickness = 4.0;
    constexpr double kDash = 8.0;
    forEachPixelIn(dest.width(), dest.height(), exit, [&](int x, int y, Vec2 local) {
        const bool onShortSide = exit.half.x - std::fabs(local.x) < kThickness;
        const bool onLongSide = exit.half.y - std::fabs(local.y) < kThickness;
        if (!onShortSide && !onLongSide) return;
        const double along = onShortSide ? local.y : local.x;
        const bool light = static_cast<long long>(std::floor(along / kDash)) % 2 == 0;
        dest.set(x, y, light ? kWhite : kWallEdge);
    });
}

// Which way the exit's arrows point: along whichever axis of the exit box leads away from the
// middle of the level.
Vec2 exitDirection(const Level& level) {
    const Vec2 axisX = Vec2{1.0, 0.0}.rotated(level.exit.angle);
    const Vec2 axisY = Vec2{0.0, 1.0}.rotated(level.exit.angle);
    const Vec2 away = level.exit.center - level.size * 0.5;
    const Vec2 axis = std::fabs(away.dot(axisX)) >= std::fabs(away.dot(axisY)) ? axisX : axisY;
    return away.dot(axis) < 0.0 ? axis * -1.0 : axis;
}

// The word EXIT only fits an upright zone whose arrows run sideways.
bool exitHasText(const Level& level) {
    return std::fabs(std::sin(level.exit.angle)) < 1e-6 && std::fabs(exitDirection(level).x) > 0.5 &&
           level.exit.half.x * kPixelsPerUnit * 2.0 >= textWidth("EXIT") + 12 &&
           level.exit.half.y * kPixelsPerUnit * 2.0 >= 48.0;
}

void drawExit(Raster& dest, const Level& level, const Obb& exit) {
    forEachPixelIn(dest.width(), dest.height(), exit, [&](int x, int y, Vec2 local) {
        const bool stripe = static_cast<long long>(std::floor((local.x + local.y) / 6.0)) % 2 == 0;
        dest.set(x, y, stripe ? kExitStripe : kExitTint);
    });
    drawExitBorder(dest, exit);
    if (exitHasText(level)) {
        drawText(dest, "EXIT", static_cast<int>(exit.center.x) - textWidth("EXIT") / 2,
                 static_cast<int>(exit.center.y) - 18, kWhite);
    }
}

}  // namespace

Vec2 fieldOffsetInBuffer(const Level& level) {
    return Vec2{
        std::floor((kFieldBufferWidth - level.size.x * kPixelsPerUnit) / 2.0),
        std::floor((kFieldBufferHeight - level.size.y * kPixelsPerUnit) / 2.0),
    };
}

BakedWorld bakeStaticWorld(const Level& level) {
    BakedWorld baked;
    const Vec2 offset = fieldOffsetInBuffer(level);
    const Obb field = toPixels(Obb{level.size * 0.5, level.size * 0.5, 0.0}, offset);

    for (int y = 0; y < kFieldBufferHeight; ++y) {
        for (int x = 0; x < kFieldBufferWidth; ++x) baked.pixels.set(x, y, grassAt(x, y));
    }
    // A kerb just outside the level wherever it is smaller than the buffer: this is the
    // boundary the car bumps into.
    Obb kerb = field;
    kerb.half = field.half + Vec2{6.0, 6.0};
    forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, kerb, [&](int x, int y, Vec2 local) {
        const double outside = std::max(std::fabs(local.x) - field.half.x, std::fabs(local.y) - field.half.y);
        const double along = std::fabs(local.x) - field.half.x > std::fabs(local.y) - field.half.y ? local.y : local.x;
        const bool seam = std::fmod(along + 10000.0, 20.0) < 1.0;
        baked.pixels.set(x, y, outside < 1.0 || outside > 5.0 ? kWallEdge : (seam ? kTrim : kWallTop));
    });
    forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, field, [&](int x, int y, Vec2) {
        baked.pixels.set(x, y, asphaltAt(x, y));
        baked.ground[groundIndex(x, y)] = true;
    });
    drawCracks(baked, field);
    drawExit(baked.pixels, level, toPixels(level.exit, offset));

    for (const Obb& unitLine : parkingLines(level)) {
        Obb line = toPixels(unitLine, offset);
        line.center = snapCentre(line.center, line.angle, VehicleDimensions{line.half.x * 2.0, line.half.y * 2.0});
        // Worn paint: some pixels are missing.
        forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, line, [&](int x, int y, Vec2) {
            if (pixelHash(x + 53, y + 19) % 9 != 0) baked.pixels.set(x, y, kLinePaint);
        });
    }

    // All shadows first, so that no shadow ever falls onto a wall or another car.
    for (const Obb& wall : level.walls) {
        forEachPixelIn(kFieldBufferWidth, kFieldBufferHeight, translated(toPixels(wall, offset), kShadowOffset),
                       [&](int x, int y, Vec2) {
                           if (baked.ground[groundIndex(x, y)]) baked.pixels.set(x, y, kWallEdge);
                       });
    }
    for (const ParkedCar& car : level.cars) {
        castSpriteShadow(baked.pixels, baked.ground, buildParkedCarRaster(car.type, car.color),
                         snappedBox(car.pose, dimensionsOf(car.type), offset));
    }

    for (const Obb& wall : level.walls) {
        drawWall(baked, toPixels(wall, offset));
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
void drawExitArrow(Raster& frame, const Level& level, const Obb& exit, double animTimeSeconds) {
    static const std::vector<std::string> kChevron = {
        "PPPP......", ".PPPP.....", "..PPPP....", "...PPPP...", "....PPPP..", ".....PPPP.", "......PPPP",
        "......PPPP", ".....PPPP.", "....PPPP..", "...PPPP...", "..PPPP....", ".PPPP.....", "PPPP......",
    };
    constexpr double kStepsPerSecondShown = 2.5;
    constexpr double kSpacing = 14.0;

    const Vec2 dir = exitDirection(level);
    const double angle = snapAngle(std::atan2(dir.y, dir.x));
    const Vec2 middle = exit.center + (exitHasText(level) ? Vec2{0.0, 9.0} : Vec2{});
    const int lit = static_cast<int>(std::floor(animTimeSeconds * kStepsPerSecondShown)) % 3;
    for (int i = 0; i < 3; ++i) {
        RoleColors colors{};
        colors.stripe = i == lit ? kWhite : kTrim;
        const Vec2 centre = snapCentre(middle + dir * ((i - 1) * kSpacing), angle, VehicleDimensions{10.0, 14.0});
        drawSprite(frame, rasterFromGrid(kChevron, colors), centre, angle);
    }
}

// A bright line around everything opaque in sprite, so that the player's car stands out from
// any background and any neighbour, without relying on its colour.
Raster outlined(const Raster& sprite, Rgba color) {
    Raster result = sprite;
    for (int y = 0; y < sprite.height(); ++y) {
        for (int x = 0; x < sprite.width(); ++x) {
            if (sprite.get(x, y).a != 0) continue;
            const bool touches = sprite.get(x - 1, y).a != 0 || sprite.get(x + 1, y).a != 0 ||
                                 sprite.get(x, y - 1).a != 0 || sprite.get(x, y + 1).a != 0;
            if (touches) result.set(x, y, color);
        }
    }
    return result;
}

// A bouncing arrow with the word YOU, shown until the player drives off. Below the car when
// there is no room above it.
void drawStartMarker(Raster& frame, Vec2 car, double animTimeSeconds) {
    constexpr int kArrowRows = 9;
    constexpr int kDistance = 30;  // clear of the car at any angle
    constexpr int kGap = 3;
    const int width = textWidth("YOU");
    Raster marker(width + 2, kTextHeight + kGap + kArrowRows + 2);

    const bool above = car.y - kDistance - marker.height() - 3 >= 0.0;
    const int textY = above ? 1 : 1 + kArrowRows + kGap;
    const int arrowY = above ? 1 + kTextHeight + kGap : 1;
    drawText(marker, "YOU", 1, textY, kFlashYellow);
    for (int row = 0; row < kArrowRows; ++row) {
        const int half = above ? kArrowRows - row : row + 1;
        for (int x = -half; x < half; ++x) marker.set(marker.width() / 2 + x, arrowY + row, kFlashYellow);
    }
    marker = outlined(marker, kBlack);

    const int bounce = static_cast<int>(std::floor(animTimeSeconds * 6.0)) % 4;
    const int lift = bounce == 3 ? 1 : bounce;
    const int x0 = std::clamp(static_cast<int>(car.x) - marker.width() / 2, 0, frame.width() - marker.width());
    const int y0 = static_cast<int>(car.y) + (above ? -kDistance - marker.height() - lift : kDistance + lift);
    for (int y = 0; y < marker.height(); ++y) {
        for (int x = 0; x < marker.width(); ++x) {
            if (marker.get(x, y).a != 0) frame.set(x0 + x, y0 + y, marker.get(x, y));
        }
    }
}

}  // namespace

void drawFrame(Raster& frame, const BakedWorld& baked, const Level& level, double animTimeSeconds,
               const CarVisual& visual, const SparkSystem& sparks) {
    const Vec2 offset = fieldOffsetInBuffer(level);
    drawExitArrow(frame, level, toPixels(level.exit, offset), animTimeSeconds);

    const Obb car = snappedBox(visual.pose, dimensionsOf(VehicleType::Sedan), offset);
    const Raster sprite = buildPlayerCarRaster(visual);
    castSpriteShadow(frame, baked.ground, sprite, car);
    const bool blink = visual.waiting && std::fmod(animTimeSeconds, 0.8) >= 0.4;
    drawSprite(frame, outlined(sprite, blink ? kFlashYellow : kWhite), car.center, car.angle);
    if (visual.waiting) drawStartMarker(frame, car.center, animTimeSeconds);

    drawSparks(frame, sparks, offset);
}

}  // namespace gridlock::render
