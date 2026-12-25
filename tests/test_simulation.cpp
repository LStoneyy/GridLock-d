#include <cmath>
#include <random>
#include <string>

#include <doctest/doctest.h>

#include "core/simulation.hpp"

using gridlock::boundaryWalls;
using gridlock::CollisionEvent;
using gridlock::DriveInput;
using gridlock::DriveScriptStep;
using gridlock::Obb;
using gridlock::Obstacle;
using gridlock::parseDriveScript;
using gridlock::Pose;
using gridlock::Simulation;
using gridlock::Vec2;
using gridlock::VehicleParams;

namespace {
constexpr double kDt = 1.0 / 120.0;
constexpr int kWallId = 1;

// A simple scene for the collision-behavior tests below: one thin wall straight ahead of a
// car starting at the origin facing east (angle 0), nothing else around.
Simulation makeWallScene(VehicleParams params, double wallX) {
    std::vector<Obstacle> obstacles;
    obstacles.push_back(Obstacle{kWallId, Obb{Vec2{wallX, 0.0}, Vec2{2.0, 50.0}, 0.0}});
    return Simulation(params, obstacles, Pose{Vec2{0.0, 0.0}, 0.0});
}

}  // namespace

TEST_CASE("frontal impact at full speed rebounds at or below 15px/s with exactly one event") {
    VehicleParams params;  // spec defaults
    Simulation sim = makeWallScene(params, 80.0);

    DriveInput throttle;
    throttle.throttle = true;

    std::vector<CollisionEvent> events;
    for (int i = 0; i < 400 && events.empty(); ++i) {
        events = sim.step(throttle, kDt);
    }
    REQUIRE(events.size() == 1);
    CHECK(events[0].obstacleId == kWallId);
    CHECK(std::fabs(sim.state().speed) <= 15.0 + 1e-9);
}

TEST_CASE("holding throttle into a wall for 5s yields exactly one event") {
    VehicleParams params;
    Simulation sim = makeWallScene(params, 80.0);

    DriveInput throttle;
    throttle.throttle = true;

    int totalEvents = 0;
    const int steps = static_cast<int>(5.0 / kDt);  // 600 steps
    for (int i = 0; i < steps; ++i) {
        totalEvents += static_cast<int>(sim.step(throttle, kDt).size());
    }
    CHECK(totalEvents == 1);
}

TEST_CASE("leaving an obstacle for more than 0.3s reports a second event on re-contact") {
    // Deliberately exaggerated params so a step reliably saturates speed in one step,
    // making the approach/retreat distances per step predictable; only this test's own
    // contact-gap bookkeeping is under test, not the default tuning numbers.
    VehicleParams params;
    params.length = 10.0;
    params.width = 6.0;
    params.maxSpeedForward = 1000.0;
    params.maxSpeedReverse = 1000.0;
    params.acceleration = 1.0e6;
    params.brakeDeceleration = 1.0e6;
    params.coastDeceleration = 1.0e6;
    Simulation sim = makeWallScene(params, 100.0);

    DriveInput throttle;
    throttle.throttle = true;
    DriveInput reverse;
    reverse.reverse = true;

    std::vector<CollisionEvent> events;
    for (int i = 0; i < 200 && events.empty(); ++i) {
        events = sim.step(throttle, kDt);
    }
    REQUIRE(events.size() == 1);

    // Drive away for 50 steps (~0.417s, well over the 0.3s contact gap), then back in.
    for (int i = 0; i < 50; ++i) {
        sim.step(reverse, kDt);
    }
    int newEvents = 0;
    for (int i = 0; i < 50; ++i) {
        newEvents += static_cast<int>(sim.step(throttle, kDt).size());
    }
    CHECK(newEvents == 1);
}

TEST_CASE("leaving an obstacle for less than 0.3s does not report a second event") {
    VehicleParams params;
    params.length = 10.0;
    params.width = 6.0;
    params.maxSpeedForward = 1000.0;
    params.maxSpeedReverse = 1000.0;
    params.acceleration = 1.0e6;
    params.brakeDeceleration = 1.0e6;
    params.coastDeceleration = 1.0e6;
    Simulation sim = makeWallScene(params, 100.0);

    DriveInput throttle;
    throttle.throttle = true;
    DriveInput reverse;
    reverse.reverse = true;

    std::vector<CollisionEvent> events;
    for (int i = 0; i < 200 && events.empty(); ++i) {
        events = sim.step(throttle, kDt);
    }
    REQUIRE(events.size() == 1);

    // Drive away for only 5 steps (~0.042s, well under the 0.3s contact gap), then back in.
    for (int i = 0; i < 5; ++i) {
        sim.step(reverse, kDt);
    }
    int newEvents = 0;
    for (int i = 0; i < 50; ++i) {
        newEvents += static_cast<int>(sim.step(throttle, kDt).size());
    }
    CHECK(newEvents == 0);
}

TEST_CASE("sliding along a wall is one contact and does not stop the car") {
    VehicleParams params;
    // Car touching a long wall on its right-hand side, steering slightly into it now and then.
    std::vector<Obstacle> obstacles{Obstacle{kWallId, Obb{Vec2{500.0, 8.0}, Vec2{600.0, 2.0}, 0.0}}};
    Simulation sim(params, obstacles, Pose{Vec2{0.0, 0.0}, 0.0});

    int totalEvents = 0;
    for (int i = 0; i < 600; ++i) {
        DriveInput input;
        input.throttle = true;
        input.right = i % 60 < 3;
        totalEvents += static_cast<int>(sim.step(input, kDt).size());
        if (i > 120) {
            REQUIRE(sim.state().speed > 20.0);
        }
    }
    CHECK(totalEvents == 1);
}

TEST_CASE("two distinct obstacles touched in the same step both report") {
    VehicleParams params;
    std::vector<Obstacle> obstacles;
    // Two separate obstacles positioned side by side across the car's width, both reached at
    // the same forward position: top-half and bottom-half of the car's path, each a distinct
    // id. half.y = 6 for the default car, centered at y = 9 => spans y 3..15.
    obstacles.push_back(Obstacle{1, Obb{Vec2{40.0, 5.0}, Vec2{2.0, 3.0}, 0.0}});   // y 2..8
    obstacles.push_back(Obstacle{2, Obb{Vec2{40.0, 13.0}, Vec2{2.0, 3.0}, 0.0}});  // y 10..16
    Simulation sim(params, obstacles, Pose{Vec2{0.0, 9.0}, 0.0});

    DriveInput throttle;
    throttle.throttle = true;
    std::vector<CollisionEvent> events;
    for (int i = 0; i < 400 && events.empty(); ++i) {
        events = sim.step(throttle, kDt);
    }
    REQUIRE(events.size() == 2);
    CHECK(events[0].obstacleId != events[1].obstacleId);
}

TEST_CASE("obstacles sharing one id count as a single contact for one event") {
    VehicleParams params;
    std::vector<Obstacle> obstacles;
    // Same layout as above, but both halves share one obstacle id (like the four boundary
    // walls do): touching both at once must still report only one event.
    obstacles.push_back(Obstacle{5, Obb{Vec2{40.0, 5.0}, Vec2{2.0, 3.0}, 0.0}});
    obstacles.push_back(Obstacle{5, Obb{Vec2{40.0, 13.0}, Vec2{2.0, 3.0}, 0.0}});
    Simulation sim(params, obstacles, Pose{Vec2{0.0, 9.0}, 0.0});

    DriveInput throttle;
    throttle.throttle = true;
    std::vector<CollisionEvent> events;
    for (int i = 0; i < 400 && events.empty(); ++i) {
        events = sim.step(throttle, kDt);
    }
    REQUIRE(events.size() == 1);
    CHECK(events[0].obstacleId == 5);
}

TEST_CASE("identical input sequences produce a bit-identical final state") {
    VehicleParams params;
    std::vector<Obstacle> obstacles;
    obstacles.push_back(Obstacle{kWallId, Obb{Vec2{60.0, 0.0}, Vec2{2.0, 50.0}, 0.0}});
    const Pose start{Vec2{0.0, 0.0}, 0.0};

    Simulation a(params, obstacles, start);
    Simulation b(params, obstacles, start);

    for (int i = 0; i < 2000; ++i) {
        DriveInput input;
        input.throttle = (i % 7) < 5;
        input.reverse = (i % 11) == 0;
        input.left = (i % 13) < 4;
        input.right = (i % 17) < 3;
        a.step(input, kDt);
        b.step(input, kDt);
    }

    CHECK(a.state().pose.pos.x == b.state().pose.pos.x);
    CHECK(a.state().pose.pos.y == b.state().pose.pos.y);
    CHECK(a.state().pose.angle == b.state().pose.angle);
    CHECK(a.state().speed == b.state().speed);
    CHECK(a.state().steer == b.state().steer);
}

TEST_CASE("reset returns to the start pose and clears hit/contact bookkeeping") {
    VehicleParams params;
    Simulation sim = makeWallScene(params, 60.0);
    DriveInput throttle;
    throttle.throttle = true;
    for (int i = 0; i < 200; ++i) {
        sim.step(throttle, kDt);
    }
    sim.reset();
    CHECK(sim.state().pose.pos.x == 0.0);
    CHECK(sim.state().pose.pos.y == 0.0);
    CHECK(sim.state().pose.angle == 0.0);
    CHECK(sim.state().speed == 0.0);
    CHECK(sim.state().steer == 0.0);

    // After reset, a fresh approach must report a fresh event (not suppressed as "still the
    // same contact" from before the reset).
    std::vector<CollisionEvent> events;
    for (int i = 0; i < 400 && events.empty(); ++i) {
        events = sim.step(throttle, kDt);
    }
    CHECK(events.size() == 1);
}

TEST_CASE("random stress: 100000 steps stay overlap-free (0.001px tolerance) and NaN-free") {
    VehicleParams params;
    std::vector<Obstacle> obstacles;
    // A crowded scene: a grid of small obstacles plus the field boundary.
    for (int gx = 0; gx < 5; ++gx) {
        for (int gy = 0; gy < 5; ++gy) {
            if (gx == 2 && gy == 2) {
                continue;  // left empty: the car starts here, see Pose below
            }
            obstacles.push_back(Obstacle{
                10 + gx * 5 + gy,
                Obb{Vec2{20.0 + gx * 25.0, 20.0 + gy * 25.0}, Vec2{6.0, 6.0}, 0.3 * (gx + gy)},
            });
        }
    }
    const auto walls = boundaryWalls(140.0, 140.0, 1, 8.0);
    obstacles.insert(obstacles.end(), walls.begin(), walls.end());

    Simulation sim(params, obstacles, Pose{Vec2{70.0, 70.0}, 0.0});

    std::mt19937 rng(12345);
    std::bernoulli_distribution coin(0.5);

    for (int i = 0; i < 100000; ++i) {
        DriveInput input;
        input.throttle = coin(rng);
        input.reverse = coin(rng);
        input.left = coin(rng);
        input.right = coin(rng);
        sim.step(input, kDt);

        const auto& state = sim.state();
        REQUIRE(std::isfinite(state.pose.pos.x));
        REQUIRE(std::isfinite(state.pose.pos.y));
        REQUIRE(std::isfinite(state.pose.angle));
        REQUIRE(std::isfinite(state.speed));
        REQUIRE(std::isfinite(state.steer));

        const Obb carBox{state.pose.pos, Vec2{params.length / 2.0, params.width / 2.0}, state.pose.angle};
        for (const Obstacle& obstacle : sim.obstacles()) {
            const auto overlap = gridlock::intersect(carBox, obstacle.box);
            if (overlap.overlap) {
                REQUIRE(overlap.depth <= 0.001);
            }
        }
    }
}

TEST_CASE("parseDriveScript parses a well-formed script") {
    std::string error;
    const auto result = parseDriveScript("w:60,wa:120,-:30", error);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 3);

    CHECK((*result)[0].steps == 60);
    CHECK((*result)[0].input.throttle);
    CHECK_FALSE((*result)[0].input.left);

    CHECK((*result)[1].steps == 120);
    CHECK((*result)[1].input.throttle);
    CHECK((*result)[1].input.left);
    CHECK_FALSE((*result)[1].input.right);

    CHECK((*result)[2].steps == 30);
    CHECK_FALSE((*result)[2].input.throttle);
    CHECK_FALSE((*result)[2].input.left);
    CHECK_FALSE((*result)[2].input.right);
    CHECK_FALSE((*result)[2].input.reverse);
}

TEST_CASE("parseDriveScript accepts all four keys and a single segment") {
    std::string error;
    const auto result = parseDriveScript("wasd:5", error);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
    const DriveInput& input = (*result)[0].input;
    CHECK(input.throttle);
    CHECK(input.left);
    CHECK(input.reverse);
    CHECK(input.right);
}

TEST_CASE("parseDriveScript rejects malformed scripts") {
    std::string error;
    CHECK_FALSE(parseDriveScript("", error).has_value());
    CHECK_FALSE(parseDriveScript("w60", error).has_value());       // missing ':'
    CHECK_FALSE(parseDriveScript(":60", error).has_value());       // no keys
    CHECK_FALSE(parseDriveScript("w:", error).has_value());        // no step count
    CHECK_FALSE(parseDriveScript("w:0", error).has_value());       // step count must be positive
    CHECK_FALSE(parseDriveScript("w:-5", error).has_value());      // negative step count
    CHECK_FALSE(parseDriveScript("w:abc", error).has_value());     // non-numeric step count
    CHECK_FALSE(parseDriveScript("q:5", error).has_value());       // invalid key
    CHECK_FALSE(parseDriveScript("w:60,", error).has_value());     // trailing comma
    CHECK_FALSE(parseDriveScript("w:60,,a:10", error).has_value());  // empty segment
    CHECK(!error.empty());
}
