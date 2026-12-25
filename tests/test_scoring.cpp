#include <climits>

#include <doctest/doctest.h>

#include "core/scoring.hpp"

using gridlock::computeScore;
using gridlock::computeScoreResult;
using gridlock::computeStars;
using gridlock::kStepsPerSecond;
using gridlock::overtimeSeconds;
using gridlock::ScoringRules;

namespace {
constexpr ScoringRules kDefault{};  // 1000 / 100 / 5
}

TEST_CASE("overtimeSeconds: exactly par is 0") {
    const long steps = static_cast<long>(20.0 * kStepsPerSecond);
    CHECK(overtimeSeconds(steps, 20.0) == 0);
}

TEST_CASE("overtimeSeconds: par + 0.99s is still 0") {
    const long steps = static_cast<long>(20.99 * kStepsPerSecond);
    CHECK(overtimeSeconds(steps, 20.0) == 0);
}

TEST_CASE("overtimeSeconds: par + 1s is exactly 1, one step less is 0") {
    const long atPar = static_cast<long>(20.0 * kStepsPerSecond);
    const long exactlyOneOver = atPar + kStepsPerSecond;
    CHECK(overtimeSeconds(exactlyOneOver, 20.0) == 1);
    CHECK(overtimeSeconds(exactlyOneOver - 1, 20.0) == 0);
}

TEST_CASE("overtimeSeconds: well under par stays clamped to 0, never negative") {
    CHECK(overtimeSeconds(0, 20.0) == 0);
    CHECK(overtimeSeconds(1, 20.0) == 0);
}

TEST_CASE("overtimeSeconds: several whole seconds over par") {
    const long steps = static_cast<long>(25.0 * kStepsPerSecond);
    CHECK(overtimeSeconds(steps, 20.0) == 5);
}

TEST_CASE("computeScore: no hits, no overtime scores startScore") {
    CHECK(computeScore(kDefault, 0, 0) == 1000);
}

TEST_CASE("computeScore: exactly 600 points at the 2-star boundary") {
    // 1000 - 100*4 = 600.
    CHECK(computeScore(kDefault, 4, 0) == 600);
}

TEST_CASE("computeScore: clamped to 0, not negative, once penalties exceed startScore") {
    CHECK(computeScore(kDefault, 20, 0) == 0);
    CHECK(computeScore(kDefault, 0, 1000) == 0);
}

TEST_CASE("computeScore: custom scoring rules") {
    ScoringRules custom;
    custom.startScore = 300;
    custom.hitPenalty = 10;
    custom.secondPenalty = 1;
    CHECK(computeScore(custom, 2, 5) == 300 - 20 - 5);
}

TEST_CASE("computeScore: overflow-safe for pathological hit counts/penalties") {
    ScoringRules extreme;
    extreme.startScore = 1000;
    extreme.hitPenalty = INT_MAX;
    extreme.secondPenalty = INT_MAX;
    CHECK(computeScore(extreme, 1, 0) == 0);
    CHECK(computeScore(extreme, 0, 1) == 0);
    CHECK(computeScore(extreme, INT_MAX, INT_MAX) == 0);

    ScoringRules bigStart;
    bigStart.startScore = INT_MAX;
    bigStart.hitPenalty = 0;
    bigStart.secondPenalty = 0;
    CHECK(computeScore(bigStart, 0, 0) == INT_MAX);
}

TEST_CASE("computeStars: no hits and no overtime is 3 stars regardless of score") {
    CHECK(computeStars(kDefault, 0, 0, 1000) == 3);
}

TEST_CASE("computeStars: a hit (or overtime) but score >= 60% is 2 stars") {
    CHECK(computeStars(kDefault, 4, 0, 600) == 2);  // exactly the boundary
    CHECK(computeStars(kDefault, 1, 0, 900) == 2);
    CHECK(computeStars(kDefault, 0, 3, 985) == 2);
}

TEST_CASE("computeStars: below 60% but still completed is 1 star, even at 0 points") {
    CHECK(computeStars(kDefault, 5, 0, 500) == 1);
    CHECK(computeStars(kDefault, 20, 0, 0) == 1);
}

TEST_CASE("computeStars: custom scoring rules' own startScore sets the 60% threshold") {
    ScoringRules custom;
    custom.startScore = 300;
    custom.hitPenalty = 10;
    custom.secondPenalty = 1;
    // 300 * 0.6 = 180.
    CHECK(computeStars(custom, 1, 0, 180) == 2);
    CHECK(computeStars(custom, 1, 0, 179) == 1);
}

TEST_CASE("computeScoreResult bundles overtime, score and stars consistently") {
    const long steps = static_cast<long>(21.0 * kStepsPerSecond);  // par + 1s
    const auto result = computeScoreResult(kDefault, steps, 20.0, 2);
    CHECK(result.overtimeSeconds == 1);
    CHECK(result.score == 1000 - 200 - 5);
    CHECK(result.stars == 2);
}
