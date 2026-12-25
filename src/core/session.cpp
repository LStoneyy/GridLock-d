#include "core/session.hpp"

namespace gridlock {

Session::Session(const Level& level) : level_(level), simulation_(makeSimulation(level)) {}

bool Session::reachedExit() const {
    const VehicleParams& params = simulation_.params();
    const VehicleState& state = simulation_.state();
    const Obb carBox{state.pose.pos, Vec2{params.length / 2.0, params.width / 2.0}, state.pose.angle};
    return containsObb(level_.exit, carBox);
}

std::vector<CollisionEvent> Session::step(const DriveInput& input, double dt) {
    if (phase_ == Phase::Finished) {
        return {};
    }

    if (phase_ == Phase::Ready) {
        const bool starts = input.throttle != input.reverse;  // xor; both held counts as neither
        if (!starts) {
            // Steering alone: the wheels may turn, but the car cannot move (no throttle/
            // reverse), so this step is not counted and cannot produce a hit.
            DriveInput steerOnly;
            steerOnly.left = input.left;
            steerOnly.right = input.right;
            simulation_.step(steerOnly, dt);
            return {};
        }
        phase_ = Phase::Driving;
    }

    ++steps_;
    const std::vector<CollisionEvent> events = simulation_.step(input, dt);
    hits_ += static_cast<int>(events.size());

    if (reachedExit()) {
        phase_ = Phase::Finished;
    }
    return events;
}

void Session::reset() {
    simulation_.reset();
    phase_ = Phase::Ready;
    hits_ = 0;
    steps_ = 0;
}

int Session::score() const {
    return computeScore(level_.scoring, hits_, overtimeSeconds(steps_, level_.parTime));
}

int Session::stars() const {
    const int overtime = overtimeSeconds(steps_, level_.parTime);
    return computeStars(level_.scoring, hits_, overtime, computeScore(level_.scoring, hits_, overtime));
}

}  // namespace gridlock
