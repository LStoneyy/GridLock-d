#include <algorithm>
#include <cmath>

#include <doctest/doctest.h>

#include "core/collision.hpp"

using gridlock::boundaryWalls;
using gridlock::intersect;
using gridlock::Obb;
using gridlock::Overlap;
using gridlock::Vec2;

namespace {
constexpr double kPi = 3.14159265358979323846;

// For boundaryWalls tests only: whether a point falls inside an axis-aligned Obb.
bool pointInAabb(Vec2 point, const Obb& box) {
    return point.x >= box.center.x - box.half.x && point.x <= box.center.x + box.half.x &&
           point.y >= box.center.y - box.half.y && point.y <= box.center.y + box.half.y;
}

}  // namespace

TEST_CASE("SAT: separated boxes do not overlap") {
    const Obb a{Vec2{0.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    const Obb b{Vec2{20.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    CHECK_FALSE(intersect(a, b).overlap);
}

TEST_CASE("SAT: overlapping axis-aligned boxes report depth and a normal from obstacle to car") {
    const Obb car{Vec2{0.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    const Obb obstacle{Vec2{8.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    const Overlap result = intersect(car, obstacle);
    REQUIRE(result.overlap);
    CHECK(result.depth == doctest::Approx(2.0));
    CHECK(result.normal.x == doctest::Approx(-1.0));
    CHECK(result.normal.y == doctest::Approx(0.0));
}

TEST_CASE("SAT: a rotated box is tested against its own axes, not just the other box's") {
    const Obb car{Vec2{0.0, 0.0}, Vec2{1.0, 1.0}, kPi / 4.0};
    const Obb obstacle{Vec2{2.0, 0.0}, Vec2{1.0, 1.0}, 0.0};
    const Overlap result = intersect(car, obstacle);
    REQUIRE(result.overlap);
    const double expectedDepth = std::sqrt(2.0) + 1.0 - 2.0;
    CHECK(result.depth == doctest::Approx(expectedDepth));
    CHECK(result.normal.x == doctest::Approx(-1.0));
    CHECK(result.normal.y == doctest::Approx(0.0));
}

TEST_CASE("SAT: a box fully contained in another still gets a sensible minimum-translation result") {
    const Obb obstacle{Vec2{0.0, 0.0}, Vec2{10.0, 10.0}, 0.0};
    const Obb car{Vec2{7.0, 0.0}, Vec2{2.0, 2.0}, 0.0};
    const Overlap result = intersect(car, obstacle);
    REQUIRE(result.overlap);
    CHECK(result.depth == doctest::Approx(5.0));
    CHECK(result.normal.x == doctest::Approx(1.0));
    CHECK(result.normal.y == doctest::Approx(0.0));
}

TEST_CASE("SAT: boxes exactly touching (zero depth) do not count as an overlap") {
    const Obb a{Vec2{0.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    const Obb b{Vec2{10.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    CHECK_FALSE(intersect(a, b).overlap);
}

TEST_CASE("boundaryWalls share one id, are thick enough, and cover the corners with no gaps") {
    constexpr double kThickness = 32.0;
    const auto walls = boundaryWalls(100.0, 50.0, 7, kThickness);
    REQUIRE(walls.size() == 4);
    for (const auto& wall : walls) {
        CHECK(wall.id == 7);
        CHECK(std::min(wall.box.half.x, wall.box.half.y) * 2.0 >= kThickness - 1e-9);
    }

    // Points just outside each of the field's four corners must land in some wall.
    const Vec2 corners[4] = {{-1.0, -1.0}, {101.0, -1.0}, {-1.0, 51.0}, {101.0, 51.0}};
    for (const Vec2& corner : corners) {
        bool covered = false;
        for (const auto& wall : walls) {
            covered = covered || pointInAabb(corner, wall.box);
        }
        CHECK(covered);
    }

    // A point just inside the field must not land in any wall.
    CHECK_FALSE([&] {
        for (const auto& wall : walls) {
            if (pointInAabb(Vec2{50.0, 25.0}, wall.box)) return true;
        }
        return false;
    }());
}
