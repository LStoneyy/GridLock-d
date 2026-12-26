#include "game/render/effects.hpp"

#include <cmath>

#include "core/viewport.hpp"

namespace gridlock::render {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kDirectionCount = 8;

Vec2 directionForIndex(int index) {
    const double angle = (static_cast<double>(((index % kDirectionCount) + kDirectionCount) % kDirectionCount) * 2.0 * kPi) /
                          kDirectionCount;
    return Vec2{std::cos(angle), std::sin(angle)};
}

// Cycles through a few palette colours so a burst of sparks is not a single flat dot.
Rgba colorForIndex(int index) {
    switch (((index % 3) + 3) % 3) {
        case 0: return kFlashYellow;
        case 1: return kWhite;
        default: return kTailBright;
    }
}

}  // namespace

void SparkSystem::spawn(Vec2 point, int seed) {
    for (int i = 0; i < kSparksPerHit; ++i) {
        if (static_cast<int>(sparks_.size()) >= kMaxSparks) {
            sparks_.erase(sparks_.begin());
        }
        Spark spark;
        spark.pos = point;
        spark.velocity = directionForIndex(seed + i) * kSparkSpeed;
        spark.color = colorForIndex(seed + i);
        spark.age = 0.0;
        sparks_.push_back(spark);
    }
}

void SparkSystem::update(double dt) {
    for (Spark& spark : sparks_) {
        spark.pos = spark.pos + spark.velocity * dt;
        spark.age += dt;
    }
    std::erase_if(sparks_, [](const Spark& spark) { return spark.age >= kSparkLifetime; });
}

void SparkSystem::clear() {
    sparks_.clear();
}

void drawSparks(Raster& dest, const SparkSystem& system, Vec2 offset) {
    for (const Spark& spark : system.sparks()) {
        const Vec2 p = spark.pos * kPixelsPerUnit + offset;
        const int x = static_cast<int>(std::floor(p.x));
        const int y = static_cast<int>(std::floor(p.y));
        // Sparks shrink from 3x3 pixels to one as they burn out.
        const int size = 3 - static_cast<int>(spark.age / kSparkLifetime * 3.0);
        for (int dy = 0; dy < size; ++dy) {
            for (int dx = 0; dx < size; ++dx) dest.set(x + dx, y + dy, spark.color);
        }
    }
}

}  // namespace gridlock::render
