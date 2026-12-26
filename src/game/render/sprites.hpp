#pragma once

#include <string>
#include <vector>

#include "core/math.hpp"
#include "core/vehicle.hpp"
#include "game/render/palette.hpp"
#include "game/render/raster.hpp"

// Raylib-free: character-grid sprite definitions and the (de)rotation helpers used to place
// them. See specs/07-pixel-art.md. One char = one pixel; the grid is authored facing east
// (angle 0) at exactly dimensionsOf(type) (columns x rows = length x width).

namespace gridlock::render {

// The colours a sprite's role chars resolve to for one instance (see roleColor in sprites.cpp
// for the char table). cargo/glass/trim are shared across every car (see palette.hpp);
// only body/bodyDark (and, for the player, roofPattern) vary per instance.
struct RoleColors {
    Rgba body;
    Rgba bodyDark;
    Rgba cargo;  // cargo box of the truck
    Rgba glass;
    Rgba headlight;
    Rgba taillight;
    Rgba trim;
    Rgba roofPattern;  // only used by the player's grid, which is the only one containing 'P'
    Rgba reverseLight;  // the body colour while off
};

// Every char a grid may contain; anything else is a bug in a grid literal (see
// tests/test_sprites.cpp, which checks every grid only ever uses these).
bool isSpriteChar(char c);

// The 6 colour-swap-ready static grids (one per VehicleType) and the player's own Sedan grid
// (same silhouette, with a roof pattern baked into its chars instead of plain body).
const std::vector<std::string>& gridFor(VehicleType type);
const std::vector<std::string>& playerGrid();

// Renders one grid into a freshly built Raster the same size as the grid (and, by
// construction/the startup check below, the same size as dimensionsOf(type)/the player's
// Sedan), resolving each char via colors.
Raster rasterFromGrid(const std::vector<std::string>& grid, const RoleColors& colors);

// RoleColors for a parked car of this colour index (0-5, see core/level.hpp's ParkedCar);
// wraps modulo kCarColors.size() the same way world.cpp's old placeholder palette did.
RoleColors colorsForParkedCar(int colorIndex);

// RoleColors for the player's own car, steady (no brake/reverse) by default; braking makes
// the (otherwise dim) tail lights bright, reversing lights the separate white lamps next to
// them (speed < 0 or reverse the active drive direction, see specs/07-pixel-art.md).
RoleColors colorsForPlayer(bool braking, bool reversing);

// Builds the static Raster for a parked car of type/colorIndex: no wheels, steady lights.
// Cheap enough to call once per parked car at level-bake time (see world.cpp).
Raster buildParkedCarRaster(VehicleType type, int colorIndex);

// Everything render/world.cpp needs to draw the player's own car each frame. pose is used by
// the caller (via snapAngle/snapCentre below) to place the raster this builds in the world;
// steer/braking/reversing shape the raster itself.
struct CarVisual {
    Pose pose;
    double steer = 0.0;
    bool braking = false;
    bool reversing = false;
};

// Builds the player's own local Raster for this frame, a Sedan plus 1px of margin on every
// side: the static body grid, recoloured for braking/reversing, with both front wheels stamped at the front axle,
// rotated by visual.steer (see raster.hpp's drawSprite; wheels may stick out up to ~1px past
// the body at full lock, per specs/07-pixel-art.md).
Raster buildPlayerCarRaster(const CarVisual& visual);

// Rounds radians to the nearest 5-degree step (at most 2.5 degrees off), normalized into
// (-pi, pi], matching core/math.hpp's normalizeAngle convention; handles angles outside that
// range (e.g. 359 degrees or negative angles) the same way normalizeAngle does.
double snapAngle(double radians);

// Rounds a sprite centre to whole pixels, except that at an exact quarter-turn (0/90/180/270
// degrees, always reachable via snapAngle's 5-degree steps) the axis along which the sprite's
// (rotated) extent is odd is snapped to a half pixel instead, so the sprite's bounding box
// covers exactly its pixel rows/columns (see raster.hpp's drawSprite and
// tests/test_sprites.cpp). angleRadians is expected to already be snapAngle's output.
Vec2 snapCentre(Vec2 pos, double angleRadians, VehicleDimensions dims);

}  // namespace gridlock::render
