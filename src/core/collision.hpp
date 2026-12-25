#pragma once

#include <vector>

#include "core/math.hpp"

namespace gridlock {

// Result of testing one OBB (the car) against another (an obstacle) via SAT. normal points
// from the obstacle toward the car, along the axis of minimum penetration; depth is that
// penetration, in px. A depth of exactly 0 (pure touch, no penetration) is NOT an overlap:
// overlap is false and normal/depth are left at their defaults in that case.
struct Overlap {
    bool overlap = false;
    Vec2 normal;
    double depth = 0.0;
};

// Separating Axis Theorem test between two oriented boxes. Handles separated, overlapping,
// rotated, and fully-contained boxes (containment still yields a sensible minimum-translation
// normal/depth, the same as any other overlap: the axis of least penetration).
Overlap intersect(const Obb& car, const Obb& obstacle);

// Whether every corner of inner lies inside outer (its own rotated rectangle), edges counted
// as inside with a 1e-6 tolerance. Unlike intersect()/Overlap, this is a one-sided
// containment test: it does not imply (and is not implied by) an overlap between the two.
bool containsObb(const Obb& outer, const Obb& inner);

// A static obstacle: a parked car, a wall, etc. Several obstacles may share one id (the four
// boundary walls do, see boundaryWalls below) so that touching any of them counts as touching
// one and the same thing for hit counting.
struct Obstacle {
    int id = 0;
    Obb box;
};

// Builds the four walls surrounding a fieldWidth x fieldHeight playfield (with its near
// corner at the origin), placed just outside it and sharing obstacleId. Each wall is
// thickness px thick (default 32, comfortably more than the >= 4px the spec requires to
// rule out tunnelling at the vehicle's top speed) and extends thickness px past each of the
// field's corners, so the four walls fully cover the corners with no gaps between them.
std::vector<Obstacle> boundaryWalls(double fieldWidth, double fieldHeight, int obstacleId, double thickness = 32.0);

}  // namespace gridlock
