#include "game/render/sprites.hpp"

#include <array>
#include <cmath>
#include <cstring>

#include "core/viewport.hpp"

namespace gridlock::render {

namespace {

inline const std::vector<std::string> kCompactGrid = {
    ".....TTTTTTT.............DDTTTTTTT......",
    "....DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD.....",
    "..DDSgggDDDDDDDDDDDDDDDDggSSSSSSSSSD....",
    ".RSSLgGgggggggDGggggggGGGGGLLLLLLLLSF...",
    ".RLLgGGgggggggDGggggggGGGGGBBBBBBBBLFF..",
    "DLBBgGGSSSSSSSSSSSSSSgGhGGGGBBBSSSSSFFF.",
    "DBBBgGGSBBBBBBBBBBBBBBgGhGGGBBBBBBBBBLD.",
    "DBBgGGGSBBBBBBBBBBBBLLgGhGGGBBLBBBBBBBLD",
    "DBBgGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBBD",
    "DBBgGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBBD",
    "DBBgGGGSBBBBBBBBBBBBLLgGGGGGGBLBBBBBBBBD",
    "DBBgGGGSBBBBBBBBBBBBLLgGGGGGGBLBBBBBBBBD",
    "DBBgGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBBD",
    "DBBgGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBBD",
    "DBBgGGGSBBBBBBBBBBBBLLgGhGGGBBLBBBBBBBLD",
    "DBBBgGGSBBBBBBBBBBBBBBgGhGGGBBBBBBBBBLD.",
    "DLBBgGGSSSSSSSSSSSSSSgGhGGGGBBBSSSSSFFF.",
    ".RLLgGGgggggggDGggggggGGGGGBBBBBBBBLFF..",
    ".RSSLgGgggggggDGggggggGGGGGLLLLLLLLSF...",
    "..DDSgggDDDDDDDDDDDDDDDDggSSSSSSSSSD....",
    "....DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD.....",
    ".....TTTTTTT.............DDTTTTTTT......",
};

inline const std::vector<std::string> kSedanGrid = {
    ".......TTTTTTTT................DD.TTTTTTTT......",
    ".....DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD......",
    "...DDSSSSSgggDDDDDDDDDDDDDDDDDggSSSSSSSSSSDD....",
    "..RSSLLLLLgGGgggggggDGggggggGGGGLLLLLLLLLLSSF...",
    ".RRLLBSBBgGGGgggggggDGggggggGGGGGBBBBBBBBBLLFF..",
    ".RRBBBSBBgGGGSSSSSSSSSSSSSSgGGGGGGBBBSSSSSSSFF..",
    "DWWBBBSBBgGGGSBBBBBBBBBBBBBBgGhGGGBBBBBBBBBBSLD.",
    "DWWBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGBBLBBBBBBBSBD.",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBSBLD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBSBBD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBSBBD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGGGGGGBLBBBBBBBSBBD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGGGGGGBLBBBBBBBSBBD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBSBBD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBSBBD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGGBLBBBBBBBSBLD",
    "DWWBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGBBLBBBBBBBSBD.",
    "DWWBBBSBBgGGGSBBBBBBBBBBBBBBgGhGGGBBBBBBBBBBSLD.",
    ".RRBBBSBBgGGGSSSSSSSSSSSSSSgGGGGGGBBBSSSSSSSFF..",
    ".RRLLBSBBgGGGgggggggDGggggggGGGGGBBBBBBBBBLLFF..",
    "..RSSLLLLLgGGgggggggDGggggggGGGGLLLLLLLLLLSSF...",
    "...DDSSSSSgggDDDDDDDDDDDDDDDDDggSSSSSSSSSSDD....",
    ".....DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD......",
    ".......TTTTTTTT................DD.TTTTTTTT......",
};

inline const std::vector<std::string> kVanGrid = {
    ".......TTTTTTTT.........................TTTTTTTT........",
    "..DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD......",
    ".RSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSggggggggGGGGSSSDD....",
    "RRBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBBBBBBBBgGGGGBBSSF...",
    "DBBBBBSSSSSSSSSSSSSSSSSSSSSSSSSSBBSBBBBBBBBgGGGGGBBBFF..",
    "DGGBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBBBBBBBBgGGGGGBBBFF..",
    "DGGBBBLLLLLLLLLLLLLLLLLLLLLLLLLLBBSBBBBBBBBgGGGGGGBBFFF.",
    "DGGBBBSSSSSSSSSSSSSSSSSSSSSSSSSSBBSBSSSSSSBBgGhGGGBBBBD.",
    "DGGBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBSLLLLSBBgGhGGGBBBBBD",
    "DGGBBBLLLLLLLLLLLLLLLLLLLLLLLLLLBBSBSLLLLSBBgGhGGGGBBBBD",
    "DGGBBBSSSSSSSSSSSSSSSSSSSSSSSSSSBBSBSLLLLSBBgGhGGGGBBBBD",
    "DGGBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBSLLLLSBBgGhGGGGBBBBD",
    "DDDBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBSLLLLSBBgGGGGGGBBBBD",
    "DDDBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBSLLLLSBBgGGGGGGBBBBD",
    "DGGBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBSLLLLSBBgGhGGGGBBBBD",
    "DGGBBBSSSSSSSSSSSSSSSSSSSSSSSSSSBBSBSLLLLSBBgGhGGGGBBBBD",
    "DGGBBBLLLLLLLLLLLLLLLLLLLLLLLLLLBBSBSLLLLSBBgGhGGGGBBBBD",
    "DGGBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBSLLLLSBBgGhGGGBBBBBD",
    "DGGBBBSSSSSSSSSSSSSSSSSSSSSSSSSSBBSBSSSSSSBBgGhGGGBBBBD.",
    "DGGBBBLLLLLLLLLLLLLLLLLLLLLLLLLLBBSBBBBBBBBgGGGGGGBBFFF.",
    "DGGBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBBBBBBBBgGGGGGBBBFF..",
    "DBBBBBSSSSSSSSSSSSSSSSSSSSSSSSSSBBSBBBBBBBBgGGGGGBBBFF..",
    "RRBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBSBBBBBBBBgGGGGBBSSF...",
    ".RSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSggggggggGGGGSSSDD....",
    "..DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD......",
    ".......TTTTTTTT.........................TTTTTTTT........",
};

inline const std::vector<std::string> kTruckGrid = {
    ".DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD........TTTTTTTT.DD....",
    "DccccccccccccccccccccccccccccccccccccccccccccccccccccDDDDDDDDDDDDDDDDDDD....",
    "RccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSSSSgggggSSSSSDD..",
    "RccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDTTTDSBBBBBBgGGGGBBBD..",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDTTTDSBBBBBBgGGGGBBFFF.",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDTTTDSBBBBBBBgGGGGBFFF.",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSBBBBBBBgGGGGBFFFD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSBBBBBBBgGGGGGFFFD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSBBBBBBBgGhGGGBBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSBSSSSBBBgGhGGBBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDMMMDSBSLLSBBBgGhGGGBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDMMMDSBSLLSBBBgGhGGGBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDMMMDSBSLLSBBBgGhGGGBBD",
    "DcDCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDMMMDSBSLLSBBBgGGGGGBBD",
    "DcDCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDMMMDSBSLLSBBBgGGGGGBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDMMMDSBSLLSBBBgGhGGGBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDMMMDSBSLLSBBBgGhGGGBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDMMMDSBSLLSBBBgGhGGGBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSBSSSSBBBgGhGGBBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSBBBBBBBgGhGGGBBBD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSBBBBBBBgGGGGGFFFD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSBBBBBBBgGGGGBFFFD",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDTTTDSBBBBBBBgGGGGBFFF.",
    "DccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDTTTDSBBBBBBgGGGGBBFFF.",
    "RccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDTTTDSBBBBBBgGGGGBBBD..",
    "RccCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCclCCCCCCcDDDDDSSSSgggggSSSSSDD..",
    "DccccccccccccccccccccccccccccccccccccccccccccccccccccDDDDDDDDDDDDDDDDDDD....",
    ".DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD........TTTTTTTT.DD....",
};

inline const std::vector<std::string> kPlayerSedanGrid = {
    ".......TTTTTTTT................DD...............",
    ".....DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD......",
    "...DDSSSSSgggDDDDDDDDDDDDDDDDDggSSSSSSSSSSDD....",
    "..RSSLLLLLgGGgggggggDGggggggGGGGLLLLLLLLLLSSF...",
    ".RRLLBSBBgGGGgggggggDGggggggGGGGGBBBBBBBBBLLFF..",
    ".RRBBBSBBgGGGSSSSSSSSSSSSSSgGGGGGGBBBSSSSSSSFF..",
    "DWWBBBSBBgGGGSBBBBBBBBBBBBBBgGhGGGBBBBBBBBBBSLD.",
    "DWWBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGBBLBBBBBBBSBD.",
    "DPPPPPPPgGGGGPPPPPPPPPPPPPPPgGhGGGGPPPPPPPPPPPPD",
    "DPPPPPPPgGGGGPPPPPPPPPPPPPPPgGhGGGGPPPPPPPPPPPPD",
    "DPPPPPPPgGGGGPPPPPPPPPPPPPPPgGhGGGGPPPPPPPPPPPPD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGGGGGGBLBBBBBBBSBBD",
    "DBBBBBSBgGGGGSBBBBBBBBBBBBLLgGGGGGGBLBBBBBBBSBBD",
    "DPPPPPPPgGGGGPPPPPPPPPPPPPPPgGhGGGGPPPPPPPPPPPPD",
    "DPPPPPPPgGGGGPPPPPPPPPPPPPPPgGhGGGGPPPPPPPPPPPPD",
    "DPPPPPPPgGGGGPPPPPPPPPPPPPPPgGhGGGGPPPPPPPPPPPPD",
    "DWWBBBSBgGGGGSBBBBBBBBBBBBLLgGhGGGBBLBBBBBBBSBD.",
    "DWWBBBSBBgGGGSBBBBBBBBBBBBBBgGhGGGBBBBBBBBBBSLD.",
    ".RRBBBSBBgGGGSSSSSSSSSSSSSSgGGGGGGBBBSSSSSSSFF..",
    ".RRLLBSBBgGGGgggggggDGggggggGGGGGBBBBBBBBBLLFF..",
    "..RSSLLLLLgGGgggggggDGggggggGGGGLLLLLLLLLLSSF...",
    "...DDSSSSSgggDDDDDDDDDDDDDDDDDggSSSSSSSSSSDD....",
    ".....DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD......",
    ".......TTTTTTTT................DD...............",
};

}  // namespace

namespace {

constexpr double kPi = 3.14159265358979323846;

Rgba roleColor(char c, const RoleColors& colors) {
    switch (c) {
        case 'B': return colors.paint.body;
        case 'D': return colors.paint.dark;
        case 'S': return colors.paint.shade;
        case 'L': return colors.paint.light;
        case 'P': return colors.stripe;
        case 'R': return colors.taillight;
        case 'W': return colors.reverseLight;
        case 'F': return kHeadlight;
        case 'G': return kGlass;
        case 'g': return kGlassDark;
        case 'h': return kGlassLight;
        case 'T': return kBlack;
        case 'M': return kTrim;
        case 'C': return kCargo;
        case 'c': return kCargoSeam;
        case 'l': return kCargoLight;
        default: return kTransparent;
    }
}


}  // namespace

bool isSpriteChar(char c) {
    return c != '\0' && std::strchr(".BDSLPRWFGghTMCcl", c) != nullptr;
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
    const CarColor& paint = kCarColors[static_cast<std::size_t>(colorIndex) % kCarColors.size()];
    return RoleColors{paint, kTransparent, kTailDim, paint.body};
}

RoleColors colorsForPlayer(bool braking, bool reversing) {
    return RoleColors{kPlayerColor, kPlayerStripe, braking ? kTailBright : kTailDim,
                      reversing ? kWhite : kPlayerColor.body};
}

Raster buildParkedCarRaster(VehicleType type, int colorIndex) {
    return rasterFromGrid(gridFor(type), colorsForParkedCar(colorIndex));
}

Raster buildPlayerCarRaster(const CarVisual& visual) {
    const Raster body = rasterFromGrid(playerGrid(), colorsForPlayer(visual.braking, visual.reversing));
    Raster raster(body.width() + 2 * kPlayerMargin, body.height() + 2 * kPlayerMargin, kTransparent);
    const Vec2 centre{raster.width() / 2.0, raster.height() / 2.0};

    // The front wheels go underneath the body, so only what sticks out of the arches shows.
    const VehicleParams defaultParams;  // only wheelbase is used, same for every player car
    const double axle = defaultParams.wheelbase / 2.0 * kPixelsPerUnit;
    const double wheelY = body.height() / 2.0 - 2.0;
    const Raster wheel(8, 4, kBlack);
    drawSprite(raster, wheel, centre + Vec2{axle, -wheelY}, visual.steer);
    drawSprite(raster, wheel, centre + Vec2{axle, wheelY}, visual.steer);
    drawSprite(raster, body, centre, 0.0);
    return raster;
}

double snapAngle(double radians) {
    constexpr double kStep = 2.5 * kPi / 180.0;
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

Vec2 snapCentre(Vec2 pos, double angleRadians, VehicleDimensions extent) {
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

    const bool xExtentOdd = isOddExtent(swapped ? extent.width : extent.length);
    const bool yExtentOdd = isOddExtent(swapped ? extent.length : extent.width);
    return Vec2{snapAxis(pos.x, xExtentOdd), snapAxis(pos.y, yExtentOdd)};
}

}  // namespace gridlock::render
