#include "core/scoring.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace gridlock {

int overtimeSeconds(long steps, double parTime) {
    const double timeSeconds = static_cast<double>(steps) / kStepsPerSecond;
    const double over = timeSeconds - parTime;
    if (over <= 0.0) {
        return 0;
    }
    // Guards against float noise landing just under an exact second boundary (see header).
    const double floored = std::floor(over + 1e-9);
    return floored < 0.0 ? 0 : static_cast<int>(floored);
}

int computeScore(const ScoringRules& rules, int hits, int overtime) {
    const long long raw = static_cast<long long>(rules.startScore) -
                           static_cast<long long>(rules.hitPenalty) * static_cast<long long>(hits) -
                           static_cast<long long>(rules.secondPenalty) * static_cast<long long>(overtime);
    const long long clamped = std::clamp<long long>(raw, 0, std::numeric_limits<int>::max());
    return static_cast<int>(clamped);
}

int computeStars(const ScoringRules& rules, int hits, int overtime, int score) {
    if (hits == 0 && overtime == 0) {
        return 3;
    }
    // score >= 60% of startScore, compared as integers (score*10 >= startScore*6) to avoid
    // float rounding right at the boundary (e.g. exactly 600 of 1000).
    if (static_cast<long long>(score) * 10 >= static_cast<long long>(rules.startScore) * 6) {
        return 2;
    }
    return 1;
}

ScoreResult computeScoreResult(const ScoringRules& rules, long steps, double parTime, int hits) {
    ScoreResult result;
    result.overtimeSeconds = overtimeSeconds(steps, parTime);
    result.score = computeScore(rules, hits, result.overtimeSeconds);
    result.stars = computeStars(rules, hits, result.overtimeSeconds, result.score);
    return result;
}

}  // namespace gridlock
