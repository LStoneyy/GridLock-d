#include <doctest/doctest.h>

#include "core/viewport.hpp"

using gridlock::canvasToWindow;
using gridlock::computeViewport;
using gridlock::ScalingMode;
using gridlock::Vec2;
using gridlock::Viewport;
using gridlock::windowToCanvas;

TEST_CASE("computeViewport is 1x at exactly the canvas size") {
    const Viewport vp = computeViewport(640, 360);
    CHECK(vp.scale == 1);
    CHECK(vp.offsetX == 0);
    CHECK(vp.offsetY == 0);
}

TEST_CASE("computeViewport is 3x at 1920x1080") {
    const Viewport vp = computeViewport(1920, 1080);
    CHECK(vp.scale == 3);
    CHECK(vp.offsetX == 0);
    CHECK(vp.offsetY == 0);
}

TEST_CASE("computeViewport is 3x with a centered offset at 2000x1200") {
    const Viewport vp = computeViewport(2000, 1200);
    CHECK(vp.scale == 3);
    CHECK(vp.offsetX == 40);
    CHECK(vp.offsetY == 60);
}

TEST_CASE("computeViewport never scales below 1x") {
    const Viewport vp = computeViewport(200, 100);
    CHECK(vp.scale == 1);
}

TEST_CASE("windowToCanvas and canvasToWindow round-trip") {
    const Viewport vp = computeViewport(2000, 1200);
    const Vec2 canvasPoint{42.0, 17.0};
    const Vec2 windowPoint = canvasToWindow(vp, canvasPoint.x, canvasPoint.y);
    const auto back = windowToCanvas(vp, windowPoint.x, windowPoint.y);
    REQUIRE(back.has_value());
    CHECK(back->x == doctest::Approx(canvasPoint.x));
    CHECK(back->y == doctest::Approx(canvasPoint.y));
}

TEST_CASE("windowToCanvas rejects points in the letterbox border, including its edge") {
    const Viewport vp = computeViewport(2000, 1200);
    // offsetX=40, offsetY=60, scaled canvas spans [40,1960) x [60,1140).
    CHECK_FALSE(windowToCanvas(vp, 0.0, 0.0).has_value());
    CHECK_FALSE(windowToCanvas(vp, 39.0, 600.0).has_value());
    CHECK_FALSE(windowToCanvas(vp, 1960.0, 600.0).has_value());  // exactly on the outer edge
    CHECK_FALSE(windowToCanvas(vp, 1000.0, 1140.0).has_value());  // exactly on the outer edge
    CHECK(windowToCanvas(vp, 40.0, 60.0).has_value());
    CHECK(windowToCanvas(vp, 1959.0, 1139.0).has_value());
}


TEST_CASE("computeViewport Fit mode scales fractionally to fill the window") {
    // 1000x600: scaleX=1000/640=1.5625, scaleY=600/360=1.6667; the smaller (scaleX) wins,
    // so the window's width is filled exactly and its height is letterboxed a little.
    const Viewport vp = computeViewport(1000, 600, gridlock::ScalingMode::Fit);
    CHECK(vp.scale == doctest::Approx(1.5625));
    CHECK(vp.offsetX == doctest::Approx(0.0));
    CHECK(vp.offsetY == doctest::Approx((600.0 - 1.5625 * 360.0) / 2.0));
}

TEST_CASE("computeViewport Fit mode letterboxes a non-16:9 window, centered") {
    // 1000x1000: scaleX=1000/640=1.5625, scaleY=1000/360=2.777..; the smaller wins.
    const Viewport vp = computeViewport(1000, 1000, gridlock::ScalingMode::Fit);
    CHECK(vp.scale == doctest::Approx(1.5625));
    CHECK(vp.offsetX == doctest::Approx(0.0));
    CHECK(vp.offsetY == doctest::Approx((1000.0 - 1.5625 * 360.0) / 2.0));
}

TEST_CASE("windowToCanvas and canvasToWindow round-trip in Fit mode") {
    const Viewport vp = computeViewport(1000, 1000, gridlock::ScalingMode::Fit);
    const Vec2 canvasPoint{42.5, 17.25};
    const Vec2 windowPoint = canvasToWindow(vp, canvasPoint.x, canvasPoint.y);
    const auto back = windowToCanvas(vp, windowPoint.x, windowPoint.y);
    REQUIRE(back.has_value());
    CHECK(back->x == doctest::Approx(canvasPoint.x));
    CHECK(back->y == doctest::Approx(canvasPoint.y));
}

TEST_CASE("windowToCanvas rejects the Fit-mode letterbox border, including its edge") {
    const Viewport vp = computeViewport(1000, 1000, gridlock::ScalingMode::Fit);
    // scale=1.5625, offsetX=0, offsetY=(1000-562.5)/2=218.75; scaled canvas spans
    // [0,1000) x [218.75, 781.25).
    CHECK_FALSE(windowToCanvas(vp, 500.0, 0.0).has_value());
    CHECK_FALSE(windowToCanvas(vp, 500.0, 218.0).has_value());
    CHECK(windowToCanvas(vp, 500.0, 219.0).has_value());
    CHECK(windowToCanvas(vp, 500.0, 781.0).has_value());
    CHECK_FALSE(windowToCanvas(vp, 500.0, 782.0).has_value());
}
