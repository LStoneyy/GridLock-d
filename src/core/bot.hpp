#pragma once

#include <string>

#include "core/level.hpp"

namespace gridlock {

// Result of driving level's solved path through a real Session; see runBot.
struct BotResult {
    bool success = false;
    int hits = 0;
    int segments = 0;
    double timeSeconds = 0.0;
    // Empty on success; otherwise a short reason (why planning/replanning failed, or why the
    // segment/step budget ran out).
    std::string reason;
};

// Drives from level's start to its exit in a real Session, using only DriveInput (never
// touching the Session's state directly), replanning (see core/solver.hpp) from the actual
// pose whenever it drifts from the current plan; see specs/05-level-pruefer.md. success is
// true only once the exit is reached with 0 collisions within 100 segments. Never throws.
BotResult runBot(const Level& level);

}  // namespace gridlock
