#include <doctest/doctest.h>

#include "core/viewport.hpp"

using gridlock::canvasToWindow;
using gridlock::computeViewport;
using gridlock::Vec2;
using gridlock::Viewport;
using gridlock::windowToCanvas;

TEST_CASE("computeViewport is 1x at exactly the canvas size") {
    const Viewport vp = computeViewport(320, 180);
    CHECK(vp.scale == 1);
    CHECK(vp.offsetX == 0);
    CHECK(vp.offsetY == 0);
}

TEST_CASE("computeViewport is 3x at 960x540") {
    const Viewport vp = computeViewport(960, 540);
    CHECK(vp.scale == 3);
    CHECK(vp.offsetX == 0);
    CHECK(vp.offsetY == 0);
}

TEST_CASE("computeViewport is 3x with a centered offset at 1000x600") {
    const Viewport vp = computeViewport(1000, 600);
    CHECK(vp.scale == 3);
    CHECK(vp.offsetX == 20);
    CHECK(vp.offsetY == 30);
}

TEST_CASE("computeViewport never scales below 1x") {
    const Viewport vp = computeViewport(200, 100);
    CHECK(vp.scale == 1);
}

TEST_CASE("windowToCanvas and canvasToWindow round-trip") {
    const Viewport vp = computeViewport(1000, 600);
    const Vec2 canvasPoint{42.0, 17.0};
    const Vec2 windowPoint = canvasToWindow(vp, canvasPoint.x, canvasPoint.y);
    const auto back = windowToCanvas(vp, windowPoint.x, windowPoint.y);
    REQUIRE(back.has_value());
    CHECK(back->x == doctest::Approx(canvasPoint.x));
    CHECK(back->y == doctest::Approx(canvasPoint.y));
}

TEST_CASE("windowToCanvas rejects points in the letterbox border, including its edge") {
    const Viewport vp = computeViewport(1000, 600);
    // offsetX=20, offsetY=30, scaled canvas spans [20,980) x [30,570).
    CHECK_FALSE(windowToCanvas(vp, 0.0, 0.0).has_value());
    CHECK_FALSE(windowToCanvas(vp, 19.0, 300.0).has_value());
    CHECK_FALSE(windowToCanvas(vp, 980.0, 300.0).has_value());  // exactly on the outer edge
    CHECK_FALSE(windowToCanvas(vp, 500.0, 570.0).has_value());  // exactly on the outer edge
    CHECK(windowToCanvas(vp, 20.0, 30.0).has_value());
    CHECK(windowToCanvas(vp, 979.0, 569.0).has_value());
}
