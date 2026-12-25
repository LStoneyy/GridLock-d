#include "core/vehicle.hpp"

#include <cmath>

namespace gridlock {

namespace {

double clampTo(double value, double lo, double hi) {
    return value < lo ? lo : (value > hi ? hi : value);
}

// Moves current toward target by at most maxDelta, without ever overshooting target.
double moveToward(double current, double target, double maxDelta) {
    double diff = target - current;
    if (diff > maxDelta) {
        diff = maxDelta;
    } else if (diff < -maxDelta) {
        diff = -maxDelta;
    }
    return current + diff;
}

}  // namespace

void stepVehicle(VehicleState& state, const DriveInput& input, const VehicleParams& params, double dt) {
    // Opposite inputs held together cancel out (see DriveInput).
    const bool throttle = input.throttle && !input.reverse;
    const bool reverse = input.reverse && !input.throttle;
    const bool left = input.left && !input.right;
    const bool right = input.right && !input.left;

    // Steering: ramps toward +-maxSteerAngle while actively steering (steerRate), or back
    // toward 0 otherwise (steerReturnRate, self-centering). The wheels may turn while the car
    // is stationary; only the actual turning below depends on speed.
    const double steerDir = (right ? 1.0 : 0.0) - (left ? 1.0 : 0.0);
    if (steerDir != 0.0) {
        state.steer = moveToward(state.steer, steerDir * params.maxSteerAngle, params.steerRate * dt);
    } else {
        state.steer = moveToward(state.steer, 0.0, params.steerReturnRate * dt);
    }

    // Speed: throttle/reverse ramp toward the max speed in that direction (acceleration),
    // unless the car is currently moving the other way, in which case it brakes toward 0
    // first (brakeDeceleration); once speed reaches 0 the next step accelerates into the new
    // direction instead, since braking (0 is both "stopped" and "no longer the other way").
    // With neither held, the car coasts toward 0 (coastDeceleration), never overshooting it.
    if (throttle || reverse) {
        const double dir = throttle ? 1.0 : -1.0;
        const bool braking = (dir > 0.0 && state.speed < 0.0) || (dir < 0.0 && state.speed > 0.0);
        if (braking) {
            state.speed = moveToward(state.speed, 0.0, params.brakeDeceleration * dt);
        } else {
            const double maxSpeed = dir > 0.0 ? params.maxSpeedForward : -params.maxSpeedReverse;
            state.speed = moveToward(state.speed, maxSpeed, params.acceleration * dt);
        }
    } else {
        state.speed = moveToward(state.speed, 0.0, params.coastDeceleration * dt);
    }
    // Belt and suspenders: moveToward cannot overshoot its target, but clamp anyway so a
    // future change to the formula above can't silently break the max-speed invariant.
    state.speed = clampTo(state.speed, -params.maxSpeedReverse, params.maxSpeedForward);

    // Integrate on the rear axle (half the wheelbase behind the centre, along the current
    // heading), then convert back to the centre. Using the exact arc for constant speed/yaw
    // rate over dt (rather than a simple Euler step) keeps a full steering lock's turning
    // circle accurate regardless of dt or frame rate.
    const double angle0 = state.pose.angle;
    const Vec2 heading0{std::cos(angle0), std::sin(angle0)};
    const double halfWheelbase = params.wheelbase / 2.0;
    const Vec2 rearAxle0 = state.pose.pos - heading0 * halfWheelbase;

    // Drehrate = speed / wheelbase * tan(steer); 0 at speed 0, so a stationary car never turns
    // even with the wheels turned.
    const double omega = (state.speed / params.wheelbase) * std::tan(state.steer);
    const double angle1Raw = angle0 + omega * dt;

    Vec2 delta;
    constexpr double kOmegaEps = 1e-9;
    if (std::fabs(omega) < kOmegaEps) {
        delta = heading0 * (state.speed * dt);
    } else {
        // Exact closed-form displacement of a point moving at constant speed along a heading
        // that itself rotates at constant rate omega: integral of speed*(cos,sin)(angle0+omega*t) dt.
        delta = Vec2{
            (state.speed / omega) * (std::sin(angle1Raw) - std::sin(angle0)),
            -(state.speed / omega) * (std::cos(angle1Raw) - std::cos(angle0)),
        };
    }

    const double angle1 = normalizeAngle(angle1Raw);
    const Vec2 heading1{std::cos(angle1), std::sin(angle1)};
    state.pose.pos = rearAxle0 + delta + heading1 * halfWheelbase;
    state.pose.angle = angle1;
}

}  // namespace gridlock
