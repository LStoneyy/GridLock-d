#pragma once

#include <vector>

#include "core/level.hpp"
#include "core/math.hpp"

namespace gridlock {

// Options tuning one solve() call; see specs/05-level-pruefer.md.
struct SolverOptions {
    // How far, in px, the car is inflated on every side for edge/collision checks while the
    // search is running (the goal test itself always uses the uninflated car, see solve()).
    double margin = 1.0;
    // Node-expansion cap; past this, the search gives up (SolveStatus::LimitReached) instead
    // of proving the level unsolvable.
    long maxExpanded = 3'000'000;
};

// One step of a found path: direction (+1 forward, -1 reverse), steer (-1/0/+1, i.e.
// -maxSteerAngle/0/+maxSteerAngle) and the car's CENTRE pose right after this step (3px of
// rear-axle arc length, or less if this very step reaches the goal, see solve()).
struct PathStep {
    int direction = 0;
    int steer = 0;
    Pose pose;
};

enum class SolveStatus {
    Found,
    NotFound,
    LimitReached,
    StartTooTight,
};

struct SolveResult {
    SolveStatus status = SolveStatus::NotFound;
    std::vector<PathStep> path;
    double length = 0.0;
    int directionChanges = 0;
    long expanded = 0;
};

// Hybrid-A* search for a path from start (driving startDirection, 0 = none/undetermined) to
// level's exit; see specs/05-level-pruefer.md. Never throws.
SolveResult solve(const Level& level, const Pose& start, int startDirection, const SolverOptions& options);

}  // namespace gridlock
