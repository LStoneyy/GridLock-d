#pragma once

#include <vector>

#include "core/level.hpp"
#include "core/scoring.hpp"
#include "core/simulation.hpp"
#include "core/vehicle.hpp"

namespace gridlock {

enum class Phase { Ready, Driving, Finished };

// One attempt at a level: Ready (waiting, clock stopped) -> Driving (physics/clock/hits
// running) -> Finished (frozen). Knows nothing about raylib; see
// specs/04-spielablauf-scoring-hud.md. Keeps its own copy of the Level (copied at
// construction; later changes to the caller's Level do not affect an existing Session).
class Session {
public:
    explicit Session(const Level& level);

    // Advances by one fixed step of dt seconds (dt must stay 1.0/kStepsPerSecond across the
    // Session's life, like Simulation::step).
    //
    // Ready: steering input (left/right) still turns the wheels visually (forwarded to the
    // underlying Simulation with throttle/reverse forced off, so the car cannot move) but
    // the clock does not run and no hit can be produced. Throttle xor reverse (both held
    // together does not count) switches to Driving for this very step, which already runs
    // as a normal driving step (clock ticks, hits count).
    // Driving: normal physics, clock (whole steps, not a float accumulation) and hit
    // counting; reaching the exit (see Phase::Finished below) switches phase after hits for
    // this step are tallied, so a hit in the same step the car reaches the exit still counts.
    // Finished: a no-op; returns no events and nothing about the Session changes anymore.
    std::vector<CollisionEvent> step(const DriveInput& input, double dt);

    // Restores Ready, zero hits/steps and the vehicle's start pose, as if freshly
    // constructed (including the collision contact-gap bookkeeping, see Simulation::reset).
    void reset();

    Phase phase() const { return phase_; }
    int hits() const { return hits_; }
    long steps() const { return steps_; }
    double timeSeconds() const { return static_cast<double>(steps_) / kStepsPerSecond; }
    int score() const;
    int stars() const;
    const VehicleState& vehicle() const { return simulation_.state(); }
    const Level& level() const { return level_; }

private:
    // All four corners of the player's (Sedan) car box, at the current vehicle pose, lying
    // inside level_.exit: the Finished condition (edges count as inside, see containsObb).
    bool reachedExit() const;

    Level level_;
    Simulation simulation_;
    Phase phase_ = Phase::Ready;
    int hits_ = 0;
    long steps_ = 0;
};

}  // namespace gridlock
