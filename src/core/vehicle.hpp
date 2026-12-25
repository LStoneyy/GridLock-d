#pragma once

#include <array>
#include <cstddef>

#include "core/math.hpp"

namespace gridlock {

// Held-key state for one simulation step. Left+right together count as no steering input,
// and throttle+reverse together count as no throttle input (see stepVehicle).
struct DriveInput {
    bool throttle = false;
    bool reverse = false;
    bool left = false;
    bool right = false;
};

// Kinematic state of a vehicle. pose is the CENTRE of the car (not the rear axle used
// internally by stepVehicle for integration); speed is signed (negative = reverse); steer is
// the current front wheel angle in radians, signed the same way as Pose::angle (positive =
// clockwise, i.e. steering right).
struct VehicleState {
    Pose pose;
    double speed = 0.0;
    double steer = 0.0;
};

// Tuning values for stepVehicle, see specs/02-fahrphysik-kollision.md. Defaults are the
// player car (a Sedan, see VehicleDimensions below); length/width double as the car's
// collision box size (half-extents = {length/2, width/2}).
struct VehicleParams {
    double length = 24.0;
    double width = 12.0;
    // Distance between the front and rear axle; both sit on the car's centreline, straddling
    // the centre (so each is wheelbase/2 away from it).
    double wheelbase = 14.0;

    double maxSteerAngle = 35.0 * (3.14159265358979323846 / 180.0);
    double steerRate = 180.0 * (3.14159265358979323846 / 180.0);        // rad/s, while steering
    double steerReturnRate = 240.0 * (3.14159265358979323846 / 180.0);  // rad/s, self-centering

    double maxSpeedForward = 70.0;   // px/s
    double maxSpeedReverse = 40.0;   // px/s (magnitude; stored speed is negative in reverse)
    double acceleration = 60.0;      // px/s^2
    double brakeDeceleration = 160.0;  // px/s^2, opposite-direction input while still moving
    double coastDeceleration = 40.0;   // px/s^2, no throttle/reverse input
};

// Fixed catalogue of car sizes (length x width, in px) used for placeholder obstacle cars and
// to size the player's own car. The player always drives a Sedan.
enum class VehicleType { Compact, Sedan, Van, Truck };

struct VehicleDimensions {
    double length;
    double width;
};

inline constexpr std::array<VehicleDimensions, 4> kVehicleDimensions = {{
    {20.0, 11.0},  // Compact
    {24.0, 12.0},  // Sedan (the player's car)
    {28.0, 13.0},  // Van
    {38.0, 14.0},  // Truck
}};

inline constexpr VehicleDimensions dimensionsOf(VehicleType type) {
    return kVehicleDimensions[static_cast<std::size_t>(type)];
}

// Advances a kinematic single-track (bicycle) model by dt seconds: steering first ramps
// toward (or back from) the input direction, then speed ramps toward the input direction
// (braking first if that reverses the current direction of travel), then the pose is
// integrated on the rear axle (an exact circular arc for the dt, for accuracy) and converted
// back to the centre. The car only turns while actually moving (speed == 0 => angle unchanged,
// even though steer can still move, i.e. the wheels may turn while standing still).
void stepVehicle(VehicleState& state, const DriveInput& input, const VehicleParams& params, double dt);

}  // namespace gridlock
