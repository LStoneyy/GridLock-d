#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/collision.hpp"
#include "core/math.hpp"
#include "core/vehicle.hpp"

namespace gridlock {

// One reported hit: this obstacle was touched this step, and had not been touched for at
// least 0.3s before that (a held, continuous contact only reports once; see Simulation::step).
struct CollisionEvent {
    int obstacleId = 0;
    double impactSpeed = 0.0;
};

// Drives one vehicle through a fixed set of static obstacles: integrates the vehicle,
// resolves any resulting overlaps, and turns sustained contact into CollisionEvents. Not
// movable/configurable beyond construction (obstacles and the start pose are fixed for the
// lifetime of the instance); reset() returns to the start pose, not a new one.
class Simulation {
public:
    Simulation(VehicleParams params, std::vector<Obstacle> obstacles, Pose startPose);

    // Advances the simulation by one fixed step of dt seconds: integrates the vehicle, then
    // resolves overlaps deepest-first for up to 4 passes. If an overlap still remains after
    // that (the car is wedged), the pose from before this step is restored and speed is set
    // to 0. Afterwards the car is always overlap-free (tolerance 0.001px, see
    // specs/02-fahrphysik-kollision.md). Returns the CollisionEvents for every obstacle newly
    // (re-)touched this step (empty if none, several if the car touches several at once).
    //
    // dt must stay the same across calls for the life of one Simulation instance: the 0.3s
    // contact gap (see CollisionEvent) is tracked in whole step counts, multiplied by dt, not
    // as an accumulated float, to avoid drift; this only holds if dt itself does not drift.
    std::vector<CollisionEvent> step(const DriveInput& input, double dt);

    // Resets the vehicle to its construction-time start pose (speed and steer back to 0) and
    // clears all collision/contact bookkeeping, as if the Simulation had just been built.
    void reset();

    const VehicleState& state() const { return state_; }
    const std::vector<Obstacle>& obstacles() const { return obstacles_; }
    const VehicleParams& params() const { return params_; }

private:
    VehicleParams params_;
    std::vector<Obstacle> obstacles_;
    Pose startPose_;

    VehicleState state_;
    std::uint64_t stepCount_ = 0;
    // Step index (stepCount_ at the time) of the last step each obstacle id was touched.
    std::unordered_map<int, std::uint64_t> lastContactStep_;
};

// One segment of a --drive script: hold this input for this many simulation steps.
struct DriveScriptStep {
    DriveInput input;
    int steps = 0;
};

// Parses a --drive script: comma-separated segments "KEYS:STEPS", e.g. "w:60,wa:120,-:30".
// KEYS is a non-empty combination of the letters w/a/s/d (mapped to
// throttle/left/reverse/right respectively, matching the game's WASD scheme) in any order,
// without repeats, or the single character "-" for no keys held. STEPS is a positive
// (decimal, no leading "+") integer, the number of simulation steps to hold that input for.
// On success, returns the parsed segments (never empty, since an empty script is malformed).
// On a malformed script, returns std::nullopt and writes a human-readable reason to error.
std::optional<std::vector<DriveScriptStep>> parseDriveScript(std::string_view text, std::string& error);

}  // namespace gridlock
