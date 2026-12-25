#pragma once

namespace gridlock {

// Scoring parameters for one level; see specs/04-spielablauf-scoring-hud.md for how these are
// used (phase 4 adds the scoring functions themselves). Defaults match that spec; a level's
// "scoring" JSON object may override any subset of these fields (see core/level.hpp).
struct ScoringRules {
    int startScore = 1000;
    int hitPenalty = 100;
    int secondPenalty = 5;
};

}  // namespace gridlock
