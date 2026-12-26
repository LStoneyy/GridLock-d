#pragma once

#include <array>
#include <cmath>

namespace gridlock {

// A 2D vector/point in world (level/physics) units; see core/viewport.hpp's kPixelsPerUnit
// for how many canvas pixels one such unit covers on screen (see specs/01-fundament.md).
// double precision throughout core, matching the simulation.
struct Vec2 {
    double x = 0.0;
    double y = 0.0;

    Vec2 operator+(const Vec2& other) const { return {x + other.x, y + other.y}; }
    Vec2 operator-(const Vec2& other) const { return {x - other.x, y - other.y}; }
    Vec2 operator*(double scalar) const { return {x * scalar, y * scalar}; }
    Vec2 operator-() const { return {-x, -y}; }

    double dot(const Vec2& other) const { return x * other.x + y * other.y; }
    double length() const { return std::sqrt(dot(*this)); }

    Vec2 normalized() const {
        const double len = length();
        return len > 0.0 ? Vec2{x / len, y / len} : Vec2{0.0, 0.0};
    }

    // Rotates by angle radians. 0 = east, positive = clockwise, since y points down.
    Vec2 rotated(double angle) const {
        const double c = std::cos(angle);
        const double s = std::sin(angle);
        return {x * c - y * s, x * s + y * c};
    }
};

inline Vec2 operator*(double scalar, const Vec2& v) { return v * scalar; }

// Position and heading of an object. angle: radians, 0 = east, positive = clockwise (y down).
struct Pose {
    Vec2 pos;
    double angle = 0.0;
};

// Oriented bounding box: a rectangle centered at center, with half-extents along its own
// (rotated) local x/y axes, rotated by angle (same convention as Pose::angle).
struct Obb {
    Vec2 center;
    Vec2 half;
    double angle = 0.0;

    // Returns the four corners in a fixed, consistent order (not axis-aligned unless
    // angle == 0): local (+half.x,+half.y), (-half.x,+half.y), (-half.x,-half.y),
    // (+half.x,-half.y), rotated into world space.
    std::array<Vec2, 4> corners() const {
        const Vec2 axisX = Vec2{1.0, 0.0}.rotated(angle);
        const Vec2 axisY = Vec2{0.0, 1.0}.rotated(angle);
        const Vec2 ex = axisX * half.x;
        const Vec2 ey = axisY * half.y;
        return {
            center + ex + ey,
            center - ex + ey,
            center - ex - ey,
            center + ex - ey,
        };
    }
};

// Normalizes an angle (radians) into (-pi, pi].
inline double normalizeAngle(double angle) {
    return std::atan2(std::sin(angle), std::cos(angle));
}

// Interpolates between two angles (radians) by the shortest direction, at t in [0, 1].
inline double lerpAngle(double from, double to, double t) {
    double delta = normalizeAngle(to - from);
    return from + delta * t;
}

}  // namespace gridlock
