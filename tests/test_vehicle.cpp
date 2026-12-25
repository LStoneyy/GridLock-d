#include <cmath>

#include <doctest/doctest.h>

#include "core/vehicle.hpp"

using gridlock::DriveInput;
using gridlock::VehicleParams;
using gridlock::VehicleState;
using gridlock::VehicleType;
using gridlock::dimensionsOf;
using gridlock::stepVehicle;

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kDt = 1.0 / 120.0;

gridlock::Vec2 rearAxle(const VehicleState& state, const VehicleParams& params) {
    const gridlock::Vec2 heading{std::cos(state.pose.angle), std::sin(state.pose.angle)};
    return state.pose.pos - heading * (params.wheelbase / 2.0);
}

// Circumradius of the circle through three points (undefined/huge if collinear).
double circumradius(gridlock::Vec2 a, gridlock::Vec2 b, gridlock::Vec2 c) {
    const double ab = (b - a).length();
    const double bc = (c - b).length();
    const double ca = (a - c).length();
    const double cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    const double area = std::fabs(cross) / 2.0;
    return (ab * bc * ca) / (4.0 * area);
}

}  // namespace

TEST_CASE("stationary car with steering input keeps its angle exactly") {
    VehicleParams params;
    VehicleState state;
    DriveInput input;
    input.right = true;
    for (int i = 0; i < 60; ++i) {
        stepVehicle(state, input, params, kDt);
    }
    CHECK(state.speed == 0.0);
    CHECK(state.pose.angle == 0.0);
    // The wheels may still turn while standing still.
    CHECK(state.steer > 0.0);
}

TEST_CASE("full steering lock drives an exact circle of radius ~20px at the rear axle") {
    VehicleParams params;
    VehicleState state;
    DriveInput input;
    input.throttle = true;
    input.right = true;

    // Run well past both the steering ramp (35deg at 180deg/s ~= 0.19s) and the speed ramp
    // (70px/s at 60px/s^2 ~= 1.17s) to saturation, then record 3 points further along the
    // now-steady circular arc.
    for (int i = 0; i < 300; ++i) {
        stepVehicle(state, input, params, kDt);
    }
    REQUIRE(state.speed == doctest::Approx(params.maxSpeedForward));
    REQUIRE(state.steer == doctest::Approx(params.maxSteerAngle));

    const gridlock::Vec2 p0 = rearAxle(state, params);
    for (int i = 0; i < 40; ++i) stepVehicle(state, input, params, kDt);
    const gridlock::Vec2 p1 = rearAxle(state, params);
    for (int i = 0; i < 40; ++i) stepVehicle(state, input, params, kDt);
    const gridlock::Vec2 p2 = rearAxle(state, params);

    const double radius = circumradius(p0, p1, p2);
    const double expectedRadius = params.wheelbase / std::tan(params.maxSteerAngle);
    CHECK(radius == doctest::Approx(expectedRadius).epsilon(0.01));
    CHECK(expectedRadius == doctest::Approx(20.0).epsilon(0.01));
}

TEST_CASE("reverse with left steer turns opposite to forward with left steer") {
    VehicleParams params;
    DriveInput forwardLeft;
    forwardLeft.throttle = true;
    forwardLeft.left = true;
    DriveInput reverseLeft;
    reverseLeft.reverse = true;
    reverseLeft.left = true;

    VehicleState forwardState;
    for (int i = 0; i < 90; ++i) stepVehicle(forwardState, forwardLeft, params, kDt);

    VehicleState reverseState;
    for (int i = 0; i < 90; ++i) stepVehicle(reverseState, reverseLeft, params, kDt);

    CHECK(forwardState.pose.angle != doctest::Approx(0.0));
    CHECK(reverseState.pose.angle != doctest::Approx(0.0));
    // Opposite sign: forward+left and reverse+left turn the heading in opposite directions.
    CHECK(forwardState.pose.angle * reverseState.pose.angle < 0.0);
}

TEST_CASE("left and right together steer as if neither were pressed") {
    VehicleParams params;
    VehicleState state;
    state.steer = 0.3;
    DriveInput input;
    input.left = true;
    input.right = true;
    stepVehicle(state, input, params, kDt);
    CHECK(state.steer < 0.3);  // returns toward 0 at steerReturnRate, same as no input
}

TEST_CASE("throttle and reverse together drive as if neither were pressed") {
    VehicleParams params;
    VehicleState state;
    state.speed = 10.0;
    DriveInput input;
    input.throttle = true;
    input.reverse = true;
    stepVehicle(state, input, params, kDt);
    CHECK(state.speed < 10.0);  // coasts toward 0, same as no input
}

TEST_CASE("forward max speed is never exceeded") {
    VehicleParams params;
    VehicleState state;
    DriveInput input;
    input.throttle = true;
    for (int i = 0; i < 1000; ++i) {
        stepVehicle(state, input, params, kDt);
        CHECK(state.speed <= params.maxSpeedForward + 1e-9);
    }
    CHECK(state.speed == doctest::Approx(params.maxSpeedForward));
}

TEST_CASE("reverse max speed is never exceeded") {
    VehicleParams params;
    VehicleState state;
    DriveInput input;
    input.reverse = true;
    for (int i = 0; i < 1000; ++i) {
        stepVehicle(state, input, params, kDt);
        CHECK(state.speed >= -params.maxSpeedReverse - 1e-9);
    }
    CHECK(state.speed == doctest::Approx(-params.maxSpeedReverse));
}

TEST_CASE("coasting to a stop ends exactly at 0, never overshooting") {
    VehicleParams params;
    VehicleState state;
    state.speed = params.coastDeceleration * kDt * 0.5;  // less than one step of coasting
    DriveInput input;
    stepVehicle(state, input, params, kDt);
    CHECK(state.speed == 0.0);
    stepVehicle(state, input, params, kDt);
    CHECK(state.speed == 0.0);
}

TEST_CASE("braking ends at 0 then accelerates into the new direction") {
    VehicleParams params;
    VehicleState state;
    state.speed = params.brakeDeceleration * kDt * 0.5;  // less than one step of braking
    DriveInput input;
    input.reverse = true;
    stepVehicle(state, input, params, kDt);
    CHECK(state.speed == 0.0);
    stepVehicle(state, input, params, kDt);
    CHECK(state.speed < 0.0);  // now accelerating backward, the new direction
}

TEST_CASE("VehicleDimensions table has the four spec sizes, player uses Sedan") {
    CHECK(dimensionsOf(VehicleType::Compact).length == doctest::Approx(20.0));
    CHECK(dimensionsOf(VehicleType::Compact).width == doctest::Approx(11.0));
    CHECK(dimensionsOf(VehicleType::Sedan).length == doctest::Approx(24.0));
    CHECK(dimensionsOf(VehicleType::Sedan).width == doctest::Approx(12.0));
    CHECK(dimensionsOf(VehicleType::Van).length == doctest::Approx(28.0));
    CHECK(dimensionsOf(VehicleType::Van).width == doctest::Approx(13.0));
    CHECK(dimensionsOf(VehicleType::Truck).length == doctest::Approx(38.0));
    CHECK(dimensionsOf(VehicleType::Truck).width == doctest::Approx(14.0));

    VehicleParams defaultParams;
    CHECK(defaultParams.length == doctest::Approx(dimensionsOf(VehicleType::Sedan).length));
    CHECK(defaultParams.width == doctest::Approx(dimensionsOf(VehicleType::Sedan).width));
}
