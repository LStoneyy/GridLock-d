#pragma once

#include <vector>

#include "core/math.hpp"
#include "game/render/palette.hpp"
#include "game/render/raster.hpp"

// Raylib-free: short, purely decorative hit sparks (see specs/07-pixel-art.md). Never reads
// or writes anything about the simulation; Play only tells it where and when a hit happened.

namespace gridlock::render {

inline constexpr int kMaxSparks = 8;
inline constexpr double kSparkLifetime = 0.3;   // seconds
inline constexpr double kSparkSpeed = 45.0;      // units/s, constant (deterministic, no RNG)
inline constexpr int kSparksPerHit = 6;

struct Spark {
    Vec2 pos;
    Vec2 velocity;
    Rgba color;
    double age = 0.0;
};

class SparkSystem {
public:
    // Spawns up to kSparksPerHit new particles at point, in a deterministic fan of directions
    // chosen from seed (e.g. the CollisionEvent's obstacleId) so repeated hits on the same
    // obstacle look the same every time. Oldest particles are dropped first if this would
    // exceed kMaxSparks alive at once.
    void spawn(Vec2 point, int seed);

    // Ages every particle by dt and drops any that reached kSparkLifetime.
    void update(double dt);

    // Drops every particle, e.g. on a level reset (see game/screens/play.cpp).
    void clear();

    const std::vector<Spark>& sparks() const { return sparks_; }

private:
    std::vector<Spark> sparks_;
};

// Draws every alive particle as a small opaque square that shrinks with age. offset is where the
// level's origin sits in dest, in pixels; spark positions are level units.
void drawSparks(Raster& dest, const SparkSystem& system, Vec2 offset);

}  // namespace gridlock::render
