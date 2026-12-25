#include <cmath>

#include <doctest/doctest.h>

#include "core/math.hpp"

using gridlock::Obb;
using gridlock::Vec2;

namespace {
constexpr double kPi = 3.14159265358979323846;
}

TEST_CASE("Vec2 rotation is clockwise with y pointing down") {
    const Vec2 east{1.0, 0.0};
    const Vec2 rotated = east.rotated(kPi / 2.0);
    CHECK(rotated.x == doctest::Approx(0.0));
    CHECK(rotated.y == doctest::Approx(1.0));
}

TEST_CASE("Vec2 rotation by a full turn returns to the start") {
    const Vec2 v{3.0, -2.0};
    const Vec2 rotated = v.rotated(2.0 * kPi);
    CHECK(rotated.x == doctest::Approx(v.x));
    CHECK(rotated.y == doctest::Approx(v.y));
}

TEST_CASE("Obb corners for an axis-aligned box") {
    const Obb box{Vec2{10.0, 20.0}, Vec2{4.0, 2.0}, 0.0};
    const auto corners = box.corners();
    CHECK(corners[0].x == doctest::Approx(14.0));
    CHECK(corners[0].y == doctest::Approx(22.0));
    CHECK(corners[1].x == doctest::Approx(6.0));
    CHECK(corners[1].y == doctest::Approx(22.0));
    CHECK(corners[2].x == doctest::Approx(6.0));
    CHECK(corners[2].y == doctest::Approx(18.0));
    CHECK(corners[3].x == doctest::Approx(14.0));
    CHECK(corners[3].y == doctest::Approx(18.0));
}

TEST_CASE("Obb corners for a rotated box stay equidistant from the center") {
    const Obb box{Vec2{0.0, 0.0}, Vec2{3.0, 1.0}, kPi / 4.0};
    const double expected = std::sqrt(3.0 * 3.0 + 1.0 * 1.0);
    for (const auto& corner : box.corners()) {
        CHECK(corner.length() == doctest::Approx(expected));
    }
}
