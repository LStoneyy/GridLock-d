#include "game/render/sprites.hpp"

#include <array>
#include <cmath>

namespace gridlock::render {

namespace {

inline const std::vector<std::string> kCompactGrid = {
    ".DDTTTDDDDDDDTTTDDD.",
    "DRBBBBBBBBBBBBBBBBFD",
    "DRBMGGGGMGGGMBBBBBFD",
    "DBGBBBBBBBBBGGBBBBBD",
    "DGGBBBBBBBBBBGGBBBBD",
    "DGGBBBBBBBBBBGGBBBBD",
    "DGGBBBBBBBBBBGGBBBBD",
    "DBGBBBBBBBBBGGBBBBBD",
    "DRBMGGGGMGGGMBBBBBFD",
    "DRBBBBBBBBBBBBBBBBFD",
    ".DDTTTDDDDDDDTTTDDD.",
};

inline const std::vector<std::string> kSedanGrid = {
    ".DDTTTTDDDDDDDDDDTTTTDD.",
    "DRBBBBBBBBBBBBBBBBBBBBFD",
    "DRBBBBMGGGGMGGGMBBBBBBFD",
    "DWBBBGBBBBBBBBBGGBBBBBBD",
    "DBBBGGBBBBBBBBBBGGBBBBBD",
    "DBBBGGBBBBBBBBBBGGBBBBBD",
    "DBBBGGBBBBBBBBBBGGBBBBBD",
    "DBBBGGBBBBBBBBBBGGBBBBBD",
    "DWBBBGBBBBBBBBBGGBBBBBBD",
    "DRBBBBMGGGGMGGGMBBBBBBFD",
    "DRBBBBBBBBBBBBBBBBBBBBFD",
    ".DDTTTTDDDDDDDDDDTTTTDD.",
};

inline const std::vector<std::string> kVanGrid = {
    ".DDTTTTDDDDDDDDDDDDTTTTDDDD.",
    "DRBBBBBBBBBBBBBBBBBBBBBBBBFD",
    "DRBBBBBBBBBBBBBBBMGGGMBBBBFD",
    "DBBDDDDDDDDDDDDBBBBBBGGBBBBD",
    "DGBBBBBBBBBBBBBBBBBBBBGGBBBD",
    "DGBBBBBBBBBBBBBBBBBBBBGGBBBD",
    "DGBDDDDDDDDDDDDBBBBBBBGGBBBD",
    "DGBBBBBBBBBBBBBBBBBBBBGGBBBD",
    "DGBBBBBBBBBBBBBBBBBBBBGGBBBD",
    "DBBDDDDDDDDDDDDBBBBBBGGBBBBD",
    "DRBBBBBBBBBBBBBBBMGGGMBBBBFD",
    "DRBBBBBBBBBBBBBBBBBBBBBBBBFD",
    ".DDTTTTDDDDDDDDDDDDTTTTDDDD.",
};

inline const std::vector<std::string> kTruckGrid = {
    "DDDDDDDDDDDDDDDDDDDDDDDDDDD..DTTTTDDD.",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDDDBBBBBBBFD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDMDBMGGGMBFD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDDDBBBBGGBBD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDDDBBBBBGGBD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDMDBBBBBGGBD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDDDBBBBBGGBD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDDDBBBBBGGBD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDMDBBBBBGGBD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDDDBBBBBGGBD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDDDBBBBGGBBD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDMDBMGGGMBFD",
    "DCCCCCMCCCCCMCCCCCMCCCCCMCDDDBBBBBBBFD",
    "DDDDDDDDDDDDDDDDDDDDDDDDDDD..DTTTTDDD.",
};

inline const std::vector<std::string> kPlayerSedanGrid = {
    ".DDTTTTDDDDDDDDDDTTTTDD.",
    "DRBBBBBBBBBBBBBBBBBBBBFD",
    "DRBBBBMGGGGMGGGMBBBBBBFD",
    "DWBBBGBBBBBBBBBGGBBBBBBD",
    "DPPPGGPPPPPPPPPPGGPPPPPD",
    "DBBBGGBBBBBBBBBBGGBBBBBD",
    "DBBBGGBBBBBBBBBBGGBBBBBD",
    "DPPPGGPPPPPPPPPPGGPPPPPD",
    "DWBBBGBBBBBBBBBGGBBBBBBD",
    "DRBBBBMGGGGMGGGMBBBBBBFD",
    "DRBBBBBBBBBBBBBBBBBBBBFD",
    ".DDTTTTDDDDDDDDDDTTTTDD.",
};

}  // namespace

namespace {

constexpr double kPi = 3.14159265358979323846;

Rgba roleColor(char c, const RoleColors& colors) {
    switch (c) {
        case '.': return kTransparent;
        case 'B': return colors.body;
        case 'D': return colors.bodyDark;
        case 'C': return colors.cargo;
        case 'T': return kBlack;
        case 'W': return colors.reverseLight;
        case 'G': return colors.glass;
        case 'F': return colors.headlight;
        case 'R': return colors.taillight;
        case 'M': return colors.trim;
        case 'P': return colors.roofPattern;
        default: return kTransparent;  // unreachable for a well-formed grid, see isSpriteChar
    }
}

// Small all-tyre patch stamped at each front wheel (see buildPlayerCarRaster); deliberately
// not a full char grid, since both wheels are identical and never colour-swapped.
Raster wheelPatch() {
    return Raster(5, 2, kBlack);
}

}  // namespace

bool isSpriteChar(char c) {
    switch (c) {
        case '.': case 'B': case 'D': case 'C': case 'G': case 'F': case 'R': case 'M': case 'P':
        case 'T': case 'W':
            return true;
        default:
            return false;
    }
}

const std::vector<std::string>& gridFor(VehicleType type) {
    switch (type) {
        case VehicleType::Compact: return kCompactGrid;
        case VehicleType::Sedan: return kSedanGrid;
        case VehicleType::Van: return kVanGrid;
        case VehicleType::Truck: return kTruckGrid;
    }
    return kSedanGrid;  // unreachable
}

const std::vector<std::string>& playerGrid() {
    return kPlayerSedanGrid;
}

Raster rasterFromGrid(const std::vector<std::string>& grid, const RoleColors& colors) {
    const int height = static_cast<int>(grid.size());
    const int width = height > 0 ? static_cast<int>(grid[0].size()) : 0;
    Raster raster(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            raster.set(x, y, roleColor(grid[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)], colors));
        }
    }
    return raster;
}

RoleColors colorsForParkedCar(int colorIndex) {
    const CarColor& color = kCarColors[static_cast<std::size_t>(colorIndex) % kCarColors.size()];
    return RoleColors{color.body, color.dark, kWallTop, kGlass, kWhite, kTailDim, kTrim, kTransparent, color.body};
}

RoleColors colorsForPlayer(bool braking, bool reversing) {
    return RoleColors{kPlayerBody, kPlayerDark, kWallTop, kGlass, kWhite, braking ? kTailBright : kTailDim,
                      kTrim, kPlayerLight, reversing ? kWhite : kPlayerBody};
}

Raster buildParkedCarRaster(VehicleType type, int colorIndex) {
    return rasterFromGrid(gridFor(type), colorsForParkedCar(colorIndex));
}

Raster buildPlayerCarRaster(const CarVisual& visual) {
    const Raster body = rasterFromGrid(playerGrid(), colorsForPlayer(visual.braking, visual.reversing));
    // 1px of margin all around, because a turned wheel sticks out that far.
    Raster raster(body.width() + 2, body.height() + 2, kTransparent);
    const Vec2 centre{raster.width() / 2.0, raster.height() / 2.0};
    drawSprite(raster, body, centre, 0.0);

    const VehicleParams defaultParams;  // only wheelbase is used, same for every player car
    const double axle = defaultParams.wheelbase / 2.0;
    const double wheelY = body.height() / 2.0 - 1.0;
    const Raster wheel = wheelPatch();
    // The half pixel keeps the 5px long wheel on whole pixels while it points straight ahead.
    drawSprite(raster, wheel, centre + Vec2{axle + 0.5, -wheelY}, visual.steer);
    drawSprite(raster, wheel, centre + Vec2{axle + 0.5, wheelY}, visual.steer);

    return raster;
}

double snapAngle(double radians) {
    constexpr double kStep = 5.0 * kPi / 180.0;
    const double normalized = normalizeAngle(radians);
    const double snapped = normalizeAngle(std::round(normalized / kStep) * kStep);
    return snapped == 0.0 ? 0.0 : snapped;  // avoid returning -0.0
}

namespace {

bool isOddExtent(double extent) { return (static_cast<long long>(std::llround(extent)) % 2) != 0; }

double snapAxis(double value, bool halfPixel) {
    return halfPixel ? std::floor(value) + 0.5 : std::round(value);
}

}  // namespace

Vec2 snapCentre(Vec2 pos, double angleRadians, VehicleDimensions dims) {
    const double deg = angleRadians * 180.0 / kPi;
    double mod90 = std::fmod(deg, 90.0);
    if (mod90 < 0.0) mod90 += 90.0;
    const bool isQuarterTurn = mod90 < 1e-6 || mod90 > 90.0 - 1e-6;
    if (!isQuarterTurn) {
        return Vec2{std::round(pos.x), std::round(pos.y)};
    }

    double mod180 = std::fmod(deg, 180.0);
    if (mod180 < 0.0) mod180 += 180.0;
    const bool swapped = std::fabs(mod180 - 90.0) < 1e-6;  // 90 or 270: length runs vertically

    const bool xExtentOdd = isOddExtent(swapped ? dims.width : dims.length);
    const bool yExtentOdd = isOddExtent(swapped ? dims.length : dims.width);
    return Vec2{snapAxis(pos.x, xExtentOdd), snapAxis(pos.y, yExtentOdd)};
}

}  // namespace gridlock::render
