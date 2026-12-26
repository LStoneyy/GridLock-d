#pragma once

#include <string>
#include <vector>

#include "core/math.hpp"
#include "core/vehicle.hpp"
#include "game/render/palette.hpp"
#include "game/render/raster.hpp"

// Raylib-free: character-grid sprite definitions and the rotation helpers used to place them.
// See specs/07-pixel-art.md. One char = one canvas pixel; a grid faces east (angle 0) and is
// kPixelsPerUnit times dimensionsOf(type) in size (columns x rows = length x width).

namespace gridlock::render {

// The colours that differ between two instances of a sprite; glass, tyres and the like are the
// same for every car (see roleColor in sprites.cpp for the char table).
struct RoleColors {
    CarColor paint;
    Rgba stripe;  // only the player's grid has any
    Rgba taillight;
    Rgba reverseLight;  // the body colour while off
};

// Every char a grid may contain; anything else is a bug in a grid literal (see
// tests/test_sprites.cpp, which checks every grid only ever uses these).
bool isSpriteChar(char c);

// The 6 colour-swap-ready static grids (one per VehicleType) and the player's own Sedan grid
// (same silhouette, with a roof pattern baked into its chars instead of plain body).
const std::vector<std::string>& gridFor(VehicleType type);
const std::vector<std::string>& playerGrid();

// Renders one grid into a new Raster of the same size, resolving each char via colors.
Raster rasterFromGrid(const std::vector<std::string>& grid, const RoleColors& colors);

// RoleColors for a parked car of this colour index (0-5, see core/level.hpp's ParkedCar).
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
    // Not driven off yet: the marker over the car is shown and its outline blinks.
    bool waiting = false;
};

// Transparent pixels around the player's body, room for the steered wheels.
inline constexpr int kPlayerMargin = 3;

// Builds the player's own Raster for this frame: a Sedan plus kPlayerMargin on every side, with
// its lights and both front wheels turned by visual.steer.
Raster buildPlayerCarRaster(const CarVisual& visual);

// Rounds radians to the nearest 2.5-degree step, normalized into
// (-pi, pi], matching core/math.hpp's normalizeAngle convention; handles angles outside that
// range (e.g. 359 degrees or negative angles) the same way normalizeAngle does.
double snapAngle(double radians);

// Rounds a sprite centre to whole pixels, except that at an exact quarter-turn (0/90/180/270
// degrees, always reachable via snapAngle's 2.5-degree steps) the axis along which the sprite's
// (rotated) extent is odd is snapped to a half pixel instead, so the sprite's bounding box
// covers exactly its pixel rows/columns (see raster.hpp's drawSprite and
// tests/test_sprites.cpp). angleRadians is expected to already be snapAngle's output.
Vec2 snapCentre(Vec2 pos, double angleRadians, VehicleDimensions extent);

}  // namespace gridlock::render
