#pragma once

#include <vector>

#include "core/collision.hpp"
#include "core/math.hpp"
#include "core/vehicle.hpp"

namespace gridlock {

// Hard-coded scene for phase 2 only (driving physics + collision): a playable sandbox, not a
// real level. Replaced by data/levels/*.json once phase 3 (level system) lands.
struct TestScene {
    double fieldWidth = 0.0;
    double fieldHeight = 0.0;
    // Shared id of the four boundary walls in obstacles (see core/collision.hpp's
    // boundaryWalls); they sit outside the field and are never drawn.
    int boundaryObstacleId = 0;
    VehicleParams playerParams;
    Pose playerStart;
    std::vector<Obstacle> obstacles;  // includes the boundary walls
};

// A playfield with a row of perpendicular-parked cars (one empty slot to aim for), one car
// parked at an angle, one freestanding wall, and the boundary walls around all of it.
TestScene buildTestScene();

}  // namespace gridlock
