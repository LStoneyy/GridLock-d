#include <cmath>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "core/collision.hpp"
#include "core/level.hpp"
#include "core/solver.hpp"

using gridlock::containsObb;
using gridlock::intersect;
using gridlock::Level;
using gridlock::levelObstacles;
using gridlock::Obb;
using gridlock::Obstacle;
using gridlock::ParkedCar;
using gridlock::Pose;
using gridlock::PathStep;
using gridlock::solve;
using gridlock::VehicleType;
using gridlock::SolveResult;
using gridlock::SolveStatus;
using gridlock::SolverOptions;
using gridlock::Vec2;
using gridlock::lerpAngle;
using gridlock::normalizeAngle;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kCarLength = 24.0;
constexpr double kCarWidth = 12.0;

Level makeLevel(Vec2 size, Pose start, Obb exit, double parTime = 60.0) {
    Level level;
    level.id = "001-test";
    level.number = 1;
    level.name = "Test";
    level.size = size;
    level.parTime = parTime;
    level.start = start;
    level.exit = exit;
    return level;
}

// Appends two walls, each thickness px thick (in x) at x = wallX, spanning the level's full
// height except for a gap of gapHeight centred at the level's mid-height.
void addVerticalGapWalls(Level& level, double wallX, double gapHeight, double thickness = 6.0) {
    const double midY = level.size.y / 2.0;
    const double gapHalf = gapHeight / 2.0;
    const double sideHeight = midY - gapHalf;
    level.walls.push_back(Obb{Vec2{wallX, sideHeight / 2.0}, Vec2{thickness / 2.0, sideHeight / 2.0}, 0.0});
    level.walls.push_back(
        Obb{Vec2{wallX, level.size.y - sideHeight / 2.0}, Vec2{thickness / 2.0, sideHeight / 2.0}, 0.0});
}

// Every PathStep's pose (and points interpolated between consecutive steps, since a single
// step may be up to 3px of rear-axle arc) must be collision-free for the *uninflated* car,
// using the same intersect() the game itself uses.
bool wholePathCollisionFree(const Level& level, const std::vector<PathStep>& path, Pose startPose) {
    const std::vector<Obstacle> obstacles = levelObstacles(level);
    const auto carFree = [&](const Pose& p) {
        const Obb box{p.pos, Vec2{kCarLength / 2.0, kCarWidth / 2.0}, p.angle};
        for (const Obstacle& o : obstacles) {
            if (intersect(box, o.box).overlap) return false;
        }
        return true;
    };

    Pose prev = startPose;
    for (const PathStep& step : path) {
        constexpr int kSamples = 8;
        for (int i = 1; i <= kSamples; ++i) {
            const double t = static_cast<double>(i) / kSamples;
            const Pose interpolated{prev.pos + (step.pose.pos - prev.pos) * t, lerpAngle(prev.angle, step.pose.angle, t)};
            if (!carFree(interpolated)) return false;
        }
        prev = step.pose;
    }
    return true;
}

}  // namespace

TEST_CASE("solve: empty field finds a straight path with no direction changes") {
    const Pose start{Vec2{30.0, 70.0}, 0.0};
    const Obb exit{Vec2{170.0, 70.0}, Vec2{20.0, 15.0}, 0.0};
    const Level level = makeLevel(Vec2{200.0, 140.0}, start, exit);

    SolverOptions options;
    const SolveResult result = solve(level, start, 0, options);
    REQUIRE(result.status == SolveStatus::Found);
    CHECK(result.directionChanges == 0);
    const double straightLine = (exit.center - start.pos).length();
    CHECK(result.length > straightLine - 30.0);
    CHECK(result.length < straightLine + 10.0);
    CHECK(wholePathCollisionFree(level, result.path, start));
}

TEST_CASE("solve: exit sealed behind a closed wall is not found, and terminates") {
    const Pose start{Vec2{30.0, 50.0}, 0.0};
    const Obb exit{Vec2{170.0, 50.0}, Vec2{15.0, 15.0}, 0.0};
    Level level = makeLevel(Vec2{200.0, 100.0}, start, exit);
    // A single wall spanning the full height: no gap anywhere, nothing can get past it.
    level.walls.push_back(Obb{Vec2{100.0, 50.0}, Vec2{3.0, 50.0}, 0.0});

    SolverOptions options;
    const SolveResult result = solve(level, start, 0, options);
    CHECK(result.status == SolveStatus::NotFound);
}

TEST_CASE("solve: a 13px gap (car fits, no reserve) is not found") {
    const Pose start{Vec2{30.0, 50.0}, 0.0};
    const Obb exit{Vec2{170.0, 50.0}, Vec2{15.0, 15.0}, 0.0};
    Level level = makeLevel(Vec2{200.0, 100.0}, start, exit);
    addVerticalGapWalls(level, 100.0, 13.0);

    SolverOptions options;
    const SolveResult result = solve(level, start, 0, options);
    CHECK(result.status == SolveStatus::NotFound);
}

TEST_CASE("solve: a straight 18px gap is found") {
    const Pose start{Vec2{30.0, 50.0}, 0.0};
    const Obb exit{Vec2{170.0, 50.0}, Vec2{15.0, 15.0}, 0.0};
    Level level = makeLevel(Vec2{200.0, 100.0}, start, exit);
    addVerticalGapWalls(level, 100.0, 18.0);

    SolverOptions options;
    const SolveResult result = solve(level, start, 0, options);
    REQUIRE(result.status == SolveStatus::Found);
    CHECK(wholePathCollisionFree(level, result.path, start));
}

TEST_CASE("solve: a dead end (wall right in front) forces a direction change from startDirection +1") {
    const Pose start{Vec2{100.0, 50.0}, 0.0};  // facing east
    const Obb exit{Vec2{30.0, 50.0}, Vec2{15.0, 15.0}, 0.0};  // behind the car, to the west
    Level level = makeLevel(Vec2{200.0, 100.0}, start, exit);
    // Wall immediately ahead: ~1.2px of clearance from the uninflated car's nose (> the
    // solver's 1px margin, so the start itself is not "too tight"), but any forward move
    // collides at its very first (1px) sample. Spans the full height: no way around it.
    level.walls.push_back(Obb{Vec2{116.2, 50.0}, Vec2{3.0, 50.0}, 0.0});

    SolverOptions options;
    const SolveResult result = solve(level, start, /*startDirection=*/1, options);
    REQUIRE(result.status == SolveStatus::Found);
    CHECK(result.directionChanges >= 1);
    REQUIRE_FALSE(result.path.empty());
    CHECK(result.path.front().direction == -1);  // the very first move must be a reverse
    CHECK(wholePathCollisionFree(level, result.path, start));
}

TEST_CASE("solve: a forced multi-point turn needs at least two direction changes") {
    // A tight parallel-parking slot: the car sits lengthwise between two parked cars (only
    // 6px of extra slot length beyond its own, 3px front and back) with a curb close on one
    // side (2px clearance) and the open lane on the other. Pulling out of a slot this tight
    // against a close curb is only possible by alternating forward/reverse while steering,
    // the real-world reason parallel-parking pull-outs need a multi-point turn.
    const Pose start{Vec2{60.0, 70.0}, 0.0};
    const Obb exit{Vec2{170.0, 86.0}, Vec2{15.0, 8.0}, 0.0};  // further down the open lane
    Level level = makeLevel(Vec2{220.0, 100.0}, start, exit);
    level.cars.push_back(ParkedCar{VehicleType::Sedan, Pose{Vec2{90.0, 70.0}, 0.0}, 0});  // ahead (east)
    level.cars.push_back(ParkedCar{VehicleType::Sedan, Pose{Vec2{30.0, 70.0}, 0.0}, 1});  // behind (west)
    level.walls.push_back(Obb{Vec2{60.0, 59.0}, Vec2{60.0, 3.0}, 0.0});  // curb to the north, 2px clearance

    SolverOptions options;
    const SolveResult result = solve(level, start, 0, options);
    REQUIRE(result.status == SolveStatus::Found);
    CHECK(result.directionChanges >= 2);
    CHECK(wholePathCollisionFree(level, result.path, start));
}

TEST_CASE("solve: StartTooTight when the start has less than the margin's clearance") {
    const Pose start{Vec2{50.0, 50.0}, 0.0};
    const Obb exit{Vec2{170.0, 50.0}, Vec2{15.0, 15.0}, 0.0};
    Level level = makeLevel(Vec2{200.0, 100.0}, start, exit);
    // Wall touching the uninflated car's side within less than 1px.
    level.walls.push_back(Obb{Vec2{50.0, 56.3}, Vec2{20.0, 0.3}, 0.0});

    SolverOptions options;
    const SolveResult result = solve(level, start, 0, options);
    CHECK(result.status == SolveStatus::StartTooTight);
}

TEST_CASE("solve: identical calls are fully deterministic") {
    const Pose start{Vec2{30.0, 50.0}, 0.0};
    const Obb exit{Vec2{170.0, 50.0}, Vec2{15.0, 15.0}, 0.0};
    Level level = makeLevel(Vec2{200.0, 100.0}, start, exit);
    addVerticalGapWalls(level, 100.0, 22.0);

    SolverOptions options;
    const SolveResult a = solve(level, start, 0, options);
    const SolveResult b = solve(level, start, 0, options);

    REQUIRE(a.status == b.status);
    CHECK(a.length == b.length);
    CHECK(a.directionChanges == b.directionChanges);
    CHECK(a.expanded == b.expanded);
    REQUIRE(a.path.size() == b.path.size());
    for (std::size_t i = 0; i < a.path.size(); ++i) {
        CHECK(a.path[i].direction == b.path[i].direction);
        CHECK(a.path[i].steer == b.path[i].steer);
        CHECK(a.path[i].pose.pos.x == b.path[i].pose.pos.x);
        CHECK(a.path[i].pose.pos.y == b.path[i].pose.pos.y);
        CHECK(a.path[i].pose.angle == b.path[i].pose.angle);
    }
}
