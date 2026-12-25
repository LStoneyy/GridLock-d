#pragma once

namespace gridlock {

// Scoring parameters for one level; see specs/04-spielablauf-scoring-hud.md for how these are
// used. Defaults match that spec; a level's "scoring" JSON object may override any subset of
// these fields (see core/level.hpp).
struct ScoringRules {
    int startScore = 1000;
    int hitPenalty = 100;
    int secondPenalty = 5;
};

// The simulation's fixed step rate, in Hz (see specs/01-fundament.md). The one place in core
// this lives; core/session.hpp's clock and the game loop (src/game/app.cpp) both derive
// their fixed dt (1.0 / kStepsPerSecond) from here instead of hardcoding 120 again.
inline constexpr int kStepsPerSecond = 120;

// Result of scoring one attempt; see computeScore/computeStars below for how each is derived.
struct ScoreResult {
    int score = 0;
    int stars = 0;
    int overtimeSeconds = 0;
};

// Whole seconds over parTime, given a whole step count at kStepsPerSecond (time is never an
// accumulated float, so this cannot drift): max(0, floor(steps/kStepsPerSecond - parTime)). A
// small epsilon absorbs floating-point rounding so an exact boundary (e.g. steps landing
// exactly on parTime + 1s) floors to the expected whole second rather than one below it.
int overtimeSeconds(long steps, double parTime);

// max(0, startScore - hitPenalty*hits - secondPenalty*overtime). Computed in 64-bit so a
// pathological number of hits/overtime seconds cannot overflow int before being clamped.
int computeScore(const ScoringRules& rules, int hits, int overtime);

// 3 stars: no hits and no overtime. 2: otherwise, score at least 60% of startScore. 1:
// otherwise (the level was merely completed; score may be 0, the level still counts as done).
int computeStars(const ScoringRules& rules, int hits, int overtime, int score);

// Convenience bundling the three functions above for one attempt's step count and hits.
ScoreResult computeScoreResult(const ScoringRules& rules, long steps, double parTime, int hits);

}  // namespace gridlock
