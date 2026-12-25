#include <cmath>
#include <string>

#include <doctest/doctest.h>

#include "core/session.hpp"

using gridlock::CollisionEvent;
using gridlock::DriveInput;
using gridlock::Level;
using gridlock::Obb;
using gridlock::Phase;
using gridlock::Pose;
using gridlock::ScoringRules;
using gridlock::Session;
using gridlock::Vec2;

namespace {

constexpr double kDt = 1.0 / 120.0;
constexpr double kPi = 3.14159265358979323846;

// A plain, empty level (no cars/walls) with a start pose and an exit placed wherever the
// test needs them; big enough that the boundary walls stay well out of the way.
Level makeLevel(Vec2 startPos, double startAngleDeg, Obb exit, double parTime = 20.0,
                 ScoringRules scoring = {}) {
    Level level;
    level.id = "001-test";
    level.number = 1;
    level.name = "Test";
    level.size = Vec2{200.0, 140.0};
    level.parTime = parTime;
    level.start = Pose{startPos, startAngleDeg * kPi / 180.0};
    level.exit = exit;
    level.scoring = scoring;
    return level;
}

DriveInput throttleInput() {
    DriveInput input;
    input.throttle = true;
    return input;
}

}  // namespace

TEST_CASE("clock stands in Ready, steering alone does not start it") {
    const Obb exit{Vec2{150.0, 70.0}, Vec2{15.0, 15.0}, 0.0};
    Session session(makeLevel(Vec2{50.0, 70.0}, 0.0, exit));

    DriveInput steer;
    steer.left = true;
    for (int i = 0; i < 50; ++i) {
        const auto events = session.step(steer, kDt);
        CHECK(events.empty());
    }
    CHECK(session.phase() == Phase::Ready);
    CHECK(session.steps() == 0);
    CHECK(session.timeSeconds() == doctest::Approx(0.0));
    // The wheels still visually turn while steering, even though the car cannot move.
    CHECK(session.vehicle().steer != doctest::Approx(0.0));
    CHECK(session.vehicle().pose.pos.x == doctest::Approx(50.0));
}

TEST_CASE("both pedals together do not start the clock") {
    const Obb exit{Vec2{150.0, 70.0}, Vec2{15.0, 15.0}, 0.0};
    Session session(makeLevel(Vec2{50.0, 70.0}, 0.0, exit));

    DriveInput both;
    both.throttle = true;
    both.reverse = true;
    for (int i = 0; i < 30; ++i) {
        session.step(both, kDt);
    }
    CHECK(session.phase() == Phase::Ready);
    CHECK(session.steps() == 0);
}

TEST_CASE("throttle alone starts Driving on that very step") {
    const Obb exit{Vec2{150.0, 70.0}, Vec2{15.0, 15.0}, 0.0};
    Session session(makeLevel(Vec2{50.0, 70.0}, 0.0, exit));
    session.step(throttleInput(), kDt);
    CHECK(session.phase() == Phase::Driving);
    CHECK(session.steps() == 1);
}

TEST_CASE("exit: three corners inside is not enough, four corners is, with a rotated exit") {
    // See the task's working notes: exit centered at (100,50), half (20,14), rotated 25deg;
    // sedan half-extents (12,6). These two car centers (angle 0) give exactly 3 and exactly 4
    // of the car's corners inside that rotated exit, with several px of margin either way.
    const Obb exit{Vec2{100.0, 50.0}, Vec2{20.0, 14.0}, 25.0 * kPi / 180.0};

    {
        Session notFinished(makeLevel(Vec2{96.9, 58.0}, 0.0, exit));
        notFinished.step(throttleInput(), kDt);
        CHECK(notFinished.phase() == Phase::Driving);
    }
    {
        Session finished(makeLevel(Vec2{100.0, 50.0}, 0.0, exit));
        finished.step(throttleInput(), kDt);
        CHECK(finished.phase() == Phase::Finished);
    }
}

TEST_CASE("a hit in the same step the car reaches the exit still counts") {
    const Vec2 startPos{100.0, 50.0};
    const Obb exit{startPos, Vec2{30.0, 30.0}, 0.0};  // generous margin around the start pose
    Level level = makeLevel(startPos, 0.0, exit);
    // A thin wall overlapping the car's start footprint by ~1.5px on its right edge (car
    // spans x in [88, 112] at this pose); well within the exit's own margin, so resolving the
    // overlap cannot push the car back out of the exit.
    level.walls.push_back(Obb{Vec2{startPos.x + 11.5, startPos.y}, Vec2{1.0, 20.0}, 0.0});

    Session session(level);
    const auto events = session.step(throttleInput(), kDt);
    CHECK(events.size() == 1);
    CHECK(session.hits() == 1);
    CHECK(session.phase() == Phase::Finished);
}

TEST_CASE("clock and hits stand after Finished; further steps are a no-op") {
    const Vec2 startPos{100.0, 50.0};
    const Obb exit{startPos, Vec2{30.0, 30.0}, 0.0};
    Session session(makeLevel(startPos, 0.0, exit));
    session.step(throttleInput(), kDt);
    REQUIRE(session.phase() == Phase::Finished);

    const long stepsAtFinish = session.steps();
    const int hitsAtFinish = session.hits();
    const auto poseAtFinish = session.vehicle().pose;

    for (int i = 0; i < 50; ++i) {
        const auto events = session.step(throttleInput(), kDt);
        CHECK(events.empty());
    }
    CHECK(session.phase() == Phase::Finished);
    CHECK(session.steps() == stepsAtFinish);
    CHECK(session.hits() == hitsAtFinish);
    CHECK(session.vehicle().pose.pos.x == doctest::Approx(poseAtFinish.pos.x));
    CHECK(session.vehicle().pose.pos.y == doctest::Approx(poseAtFinish.pos.y));
}

TEST_CASE("the clock's step count is exact") {
    const Obb exit{Vec2{190.0, 70.0}, Vec2{5.0, 5.0}, 0.0};  // far away, never reached
    Session session(makeLevel(Vec2{50.0, 70.0}, 0.0, exit));

    DriveInput steer;
    steer.left = true;
    for (int i = 0; i < 17; ++i) {
        session.step(steer, kDt);  // Ready: must not count
    }
    REQUIRE(session.steps() == 0);

    for (int i = 0; i < 123; ++i) {
        session.step(throttleInput(), kDt);
    }
    CHECK(session.steps() == 123);
    CHECK(session.timeSeconds() == doctest::Approx(123.0 / 120.0));
}

TEST_CASE("reset() after any course of action is equivalent to a fresh Session") {
    const Vec2 startPos{50.0, 70.0};
    const Obb exit{Vec2{190.0, 70.0}, Vec2{5.0, 5.0}, 0.0};
    Level level = makeLevel(startPos, 0.0, exit);
    level.walls.push_back(Obb{Vec2{80.0, 70.0}, Vec2{2.0, 20.0}, 0.0});

    Session fresh(level);
    Session used(level);
    for (int i = 0; i < 300; ++i) {
        used.step(throttleInput(), kDt);
    }
    REQUIRE(used.hits() > 0);
    REQUIRE(used.steps() > 0);

    used.reset();

    CHECK(used.phase() == fresh.phase());
    CHECK(used.hits() == fresh.hits());
    CHECK(used.steps() == fresh.steps());
    CHECK(used.vehicle().pose.pos.x == doctest::Approx(fresh.vehicle().pose.pos.x));
    CHECK(used.vehicle().pose.pos.y == doctest::Approx(fresh.vehicle().pose.pos.y));
    CHECK(used.vehicle().pose.angle == doctest::Approx(fresh.vehicle().pose.angle));
    CHECK(used.vehicle().speed == doctest::Approx(fresh.vehicle().speed));
    CHECK(used.vehicle().steer == doctest::Approx(fresh.vehicle().steer));

    // Reset also clears the hit contact-gap bookkeeping: driving straight back into the same
    // wall immediately afterwards must report a fresh hit, not a suppressed "still in
    // contact from before the reset" one.
    const auto events = used.step(throttleInput(), kDt);
    CHECK(events.empty());  // first step after reset: not touching the wall yet
    bool reHit = false;
    for (int i = 0; i < 300 && !reHit; ++i) {
        reHit = !used.step(throttleInput(), kDt).empty();
    }
    CHECK(reHit);
}

TEST_CASE("score() and stars() reflect the session's own hits and elapsed time") {
    const Vec2 startPos{100.0, 50.0};
    const Obb exit{startPos, Vec2{30.0, 30.0}, 0.0};
    Session session(makeLevel(startPos, 0.0, exit, 20.0));
    session.step(throttleInput(), kDt);
    REQUIRE(session.phase() == Phase::Finished);
    CHECK(session.hits() == 0);
    CHECK(session.score() == 1000);
    CHECK(session.stars() == 3);
}
