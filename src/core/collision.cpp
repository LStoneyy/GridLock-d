#include "core/collision.hpp"

#include <array>
#include <cmath>
#include <limits>

namespace gridlock {

namespace {

// Half-width of box, as seen when projected onto (unit) axis.
double projectedRadius(const Obb& box, const Vec2& axis) {
    const Vec2 axisX = Vec2{1.0, 0.0}.rotated(box.angle);
    const Vec2 axisY = Vec2{0.0, 1.0}.rotated(box.angle);
    return std::fabs(axisX.dot(axis)) * box.half.x + std::fabs(axisY.dot(axis)) * box.half.y;
}

}  // namespace

bool containsObb(const Obb& outer, const Obb& inner) {
    constexpr double kTolerance = 1e-6;
    const Vec2 axisX = Vec2{1.0, 0.0}.rotated(outer.angle);
    const Vec2 axisY = Vec2{0.0, 1.0}.rotated(outer.angle);
    for (const Vec2& corner : inner.corners()) {
        const Vec2 rel = corner - outer.center;
        if (std::fabs(rel.dot(axisX)) > outer.half.x + kTolerance ||
            std::fabs(rel.dot(axisY)) > outer.half.y + kTolerance) {
            return false;
        }
    }
    return true;
}

Overlap intersect(const Obb& car, const Obb& obstacle) {
    const std::array<Vec2, 4> axes = {
        Vec2{1.0, 0.0}.rotated(car.angle),
        Vec2{0.0, 1.0}.rotated(car.angle),
        Vec2{1.0, 0.0}.rotated(obstacle.angle),
        Vec2{0.0, 1.0}.rotated(obstacle.angle),
    };
    const Vec2 centerDiff = car.center - obstacle.center;

    double minDepth = std::numeric_limits<double>::infinity();
    Vec2 minNormal;

    for (const Vec2& axis : axes) {
        const double ra = projectedRadius(car, axis);
        const double rb = projectedRadius(obstacle, axis);
        const double centerDist = centerDiff.dot(axis);
        const double depth = ra + rb - std::fabs(centerDist);
        // A true separating axis (intervals disjoint, or exactly touching) means no overlap,
        // per SAT: this holds regardless of whether one box contains the other.
        if (depth <= 0.0) {
            return Overlap{false, Vec2{}, 0.0};
        }
        if (depth < minDepth) {
            minDepth = depth;
            // Orient the normal to point from the obstacle toward the car.
            minNormal = centerDist >= 0.0 ? axis : -axis;
        }
    }

    return Overlap{true, minNormal.normalized(), minDepth};
}

std::vector<Obstacle> boundaryWalls(double fieldWidth, double fieldHeight, int obstacleId, double thickness) {
    const double halfThickness = thickness / 2.0;
    const double halfWidth = fieldWidth / 2.0;
    const double halfHeight = fieldHeight / 2.0;

    return {
        // Left
        {obstacleId, Obb{Vec2{-halfThickness, halfHeight}, Vec2{halfThickness, halfHeight + thickness}, 0.0}},
        // Right
        {obstacleId,
         Obb{Vec2{fieldWidth + halfThickness, halfHeight}, Vec2{halfThickness, halfHeight + thickness}, 0.0}},
        // Top
        {obstacleId, Obb{Vec2{halfWidth, -halfThickness}, Vec2{halfWidth + thickness, halfThickness}, 0.0}},
        // Bottom
        {obstacleId,
         Obb{Vec2{halfWidth, fieldHeight + halfThickness}, Vec2{halfWidth + thickness, halfThickness}, 0.0}},
    };
}

}  // namespace gridlock
