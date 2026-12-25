#include <cmath>
#include <string>

#include <doctest/doctest.h>

#include "core/level.hpp"

using gridlock::containsObb;
using gridlock::dimensionsOf;
using gridlock::intersect;
using gridlock::Level;
using gridlock::LevelLoadResult;
using gridlock::levelObstacles;
using gridlock::makeSimulation;
using gridlock::Obb;
using gridlock::ParkedCar;
using gridlock::parseLevel;
using gridlock::Pose;
using gridlock::Vec2;
using gridlock::VehicleType;

namespace {

constexpr double kPi = 3.14159265358979323846;

const std::string kFileName = "001-first-exit.json";

const std::string kValidJson = R"({
  "formatVersion": 1,
  "name": "First Exit",
  "size": [320, 166],
  "parTime": 20,
  "start": { "pos": [40, 83], "angle": 0 },
  "exit": { "pos": [300, 83], "size": [36, 28], "angle": 0 },
  "cars": [
    { "type": "sedan", "pos": [160, 40], "angle": 90 },
    { "type": "sedan", "pos": [160, 126], "angle": 90 }
  ],
  "walls": []
})";

bool hasErrorContaining(const std::vector<std::string>& errors, const std::string& needle) {
    for (const std::string& error : errors) {
        if (error.find(needle) != std::string::npos) return true;
    }
    return false;
}

}  // namespace

TEST_CASE("parseLevel loads the spec example with the expected values") {
    const LevelLoadResult result = parseLevel(kValidJson, kFileName);
    REQUIRE(result.errors.empty());
    REQUIRE(result.level.has_value());
    const Level& level = *result.level;

    CHECK(level.id == "001-first-exit");
    CHECK(level.number == 1);
    CHECK(level.name == "First Exit");
    CHECK(level.size.x == doctest::Approx(320.0));
    CHECK(level.size.y == doctest::Approx(166.0));
    CHECK(level.parTime == doctest::Approx(20.0));
    CHECK(level.start.pos.x == doctest::Approx(40.0));
    CHECK(level.start.pos.y == doctest::Approx(83.0));
    CHECK(level.start.angle == doctest::Approx(0.0));
    CHECK(level.exit.center.x == doctest::Approx(300.0));
    CHECK(level.exit.center.y == doctest::Approx(83.0));
    CHECK(level.exit.half.x == doctest::Approx(18.0));
    CHECK(level.exit.half.y == doctest::Approx(14.0));
    REQUIRE(level.cars.size() == 2);
    CHECK(level.cars[0].type == VehicleType::Sedan);
    CHECK(level.cars[0].pose.pos.x == doctest::Approx(160.0));
    CHECK(level.cars[0].pose.pos.y == doctest::Approx(40.0));
    CHECK(level.cars[0].pose.angle == doctest::Approx(kPi / 2.0));
    CHECK(level.cars[0].color == 0);
    CHECK(level.cars[1].color == 1);
    CHECK(level.walls.empty());
    CHECK(level.scoring.startScore == 1000);
    CHECK(level.scoring.hitPenalty == 100);
    CHECK(level.scoring.secondPenalty == 5);
}

TEST_CASE("levelObstacles: boundary shares id 0, then cars, then walls, ids from 1 up") {
    const LevelLoadResult result = parseLevel(kValidJson, kFileName);
    REQUIRE(result.level.has_value());
    const auto obstacles = levelObstacles(*result.level);
    REQUIRE(obstacles.size() == 4 + 2);  // 4 boundary walls + 2 cars + 0 walls
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK(obstacles[i].id == gridlock::kBoundaryObstacleId);
    }
    CHECK(obstacles[4].id == 1);
    CHECK(obstacles[5].id == 2);
}

TEST_CASE("makeSimulation starts the player at the level's start pose") {
    const LevelLoadResult result = parseLevel(kValidJson, kFileName);
    REQUIRE(result.level.has_value());
    auto sim = makeSimulation(*result.level);
    CHECK(sim.state().pose.pos.x == doctest::Approx(40.0));
    CHECK(sim.state().pose.pos.y == doctest::Approx(83.0));
}

TEST_CASE("containsObb: a box fully inside another, including edge-touching") {
    const Obb outer{Vec2{0.0, 0.0}, Vec2{10.0, 10.0}, 0.0};
    const Obb innerFullyInside{Vec2{0.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    const Obb innerTouchingEdge{Vec2{5.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    const Obb innerOutside{Vec2{20.0, 0.0}, Vec2{5.0, 5.0}, 0.0};
    CHECK(containsObb(outer, innerFullyInside));
    CHECK(containsObb(outer, innerTouchingEdge));
    CHECK_FALSE(containsObb(outer, innerOutside));
}

TEST_CASE("malformed JSON is reported as a whole-file error") {
    const LevelLoadResult result = parseLevel("{ not json", kFileName);
    CHECK_FALSE(result.level.has_value());
    REQUIRE_FALSE(result.errors.empty());
    CHECK(hasErrorContaining(result.errors, kFileName + ": invalid JSON"));
}

TEST_CASE("empty file is reported as a whole-file error") {
    const LevelLoadResult result = parseLevel("", kFileName);
    CHECK_FALSE(result.level.has_value());
    REQUIRE_FALSE(result.errors.empty());
    CHECK(hasErrorContaining(result.errors, kFileName + ": invalid JSON"));
}

TEST_CASE("root must be a JSON object, not e.g. an array") {
    const LevelLoadResult result = parseLevel("[1, 2, 3]", kFileName);
    CHECK_FALSE(result.level.has_value());
    CHECK(hasErrorContaining(result.errors, kFileName + ": root must be a JSON object"));
}

TEST_CASE("file name must match NNN-slug.json") {
    const LevelLoadResult result = parseLevel(kValidJson, "bad name.json");
    CHECK_FALSE(result.level.has_value());
    CHECK(hasErrorContaining(result.errors, "invalid file name"));
}

TEST_CASE("file name number overflow is reported, not a crash") {
    const LevelLoadResult result = parseLevel(
        kValidJson, "99999999999999999999999999999-slug.json");
    CHECK_FALSE(result.level.has_value());
    CHECK(hasErrorContaining(result.errors, "file name number is too large"));
}

TEST_CASE("unknown top-level field is an error naming it") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [], "unexpectedField": 1
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": unexpectedField: unknown field"));
}

TEST_CASE("unknown field inside start is an error naming its path") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [10,10], "angle": 0, "extra": true},
      "exit": {"pos": [80,80], "size": [36,28]}, "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": start.extra: unknown field"));
}

TEST_CASE("formatVersion missing") {
    const std::string json = R"({
      "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": formatVersion: missing"));
}

TEST_CASE("formatVersion must be exactly 1, rejects other values") {
    const std::string json = R"({
      "formatVersion": 2, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": formatVersion: unsupported format version"));
}

TEST_CASE("formatVersion rejects a float") {
    const std::string json = R"({
      "formatVersion": 1.0, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": formatVersion: must be an integer"));
}

TEST_CASE("formatVersion rejects a boolean") {
    const std::string json = R"({
      "formatVersion": true, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": formatVersion: must be an integer"));
}

TEST_CASE("name missing") {
    const std::string json = R"({
      "formatVersion": 1, "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": name: missing"));
}

TEST_CASE("name must be 1-24 characters, rejects empty") {
    const std::string json = R"({
      "formatVersion": 1, "name": "", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": name: must be 1-24 characters"));
}

TEST_CASE("name must be 1-24 characters, rejects too long") {
    const std::string json = R"({
      "formatVersion": 1, "name": "This name is definitely far too long", "size": [100, 100],
      "parTime": 10, "start": {"pos": [20,20], "angle": 0},
      "exit": {"pos": [80,80], "size": [36,28]}, "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": name: must be 1-24 characters"));
}

TEST_CASE("name must be printable ASCII") {
    const std::string json =
        "{\"formatVersion\": 1, \"name\": \"Caf\xc3\xa9\", \"size\": [100, 100], \"parTime\": 10, "
        "\"start\": {\"pos\": [10,10], \"angle\": 0}, \"exit\": {\"pos\": [80,80], \"size\": [36,28]}, "
        "\"cars\": [], \"walls\": []}";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": name: must be printable ASCII"));
}

TEST_CASE("size missing") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": size: missing"));
}

TEST_CASE("size must be at most 320x166") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [400, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [380,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": size: must be at most 320x166"));
}

TEST_CASE("size must be positive") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [0, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": size: must be positive"));
}

TEST_CASE("a numeric literal that overflows to infinity is rejected as invalid JSON") {
    // nlohmann's own parser throws on a literal like 1e999 before any field-level check
    // ever sees it; this still satisfies "reject numbers that are not finite" (see
    // specs/03-level-system.md), just as a whole-file error rather than a per-field one.
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [1e999, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK_FALSE(result.level.has_value());
    CHECK(hasErrorContaining(result.errors, kFileName + ": invalid JSON"));
}

TEST_CASE("size[1] wrong type reports the element path") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, "oops"], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": size[1]: must be a number"));
}

TEST_CASE("parTime missing") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100],
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": parTime: missing"));
}

TEST_CASE("parTime must be greater than 0") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 0,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": parTime: must be greater than 0"));
}

TEST_CASE("start missing") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "exit": {"pos": [80,80], "size": [36,28]}, "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": start: missing"));
}

TEST_CASE("start.pos wrong shape reports start.pos") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [10], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": start.pos: must be an array of 2 numbers"));
}

TEST_CASE("start.angle missing") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [10,10]}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": start.angle: missing"));
}

TEST_CASE("exit missing") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": exit: missing"));
}

TEST_CASE("exit.angle defaults to 0 when absent") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    REQUIRE(result.level.has_value());
    CHECK(result.level->exit.angle == doctest::Approx(0.0));
}

TEST_CASE("exit short side must be at least 16px") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [15, 28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": exit.size: short side must be >= 16px"));
}

TEST_CASE("exit long side must be at least 28px") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [16, 27]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": exit.size: short side must be >= 16px"));
}

TEST_CASE("cars missing") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": cars: missing"));
}

TEST_CASE("cars may be empty") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    REQUIRE(result.level.has_value());
    CHECK(result.level->cars.empty());
}

TEST_CASE("cars[i].type missing") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [{"pos": [50, 50], "angle": 0}], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": cars[0].type: missing"));
}

TEST_CASE("cars[i].type unknown vehicle type reports the value") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [{"type": "bus", "pos": [50, 50], "angle": 0}], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + R"(: cars[0].type: unknown vehicle type "bus")"));
}

TEST_CASE("cars[i].color must be an integer in 0-5") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [{"type": "sedan", "pos": [50, 50], "angle": 0, "color": 6}], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": cars[0].color: out of range"));
}

TEST_CASE("cars[i].color default is deterministic from the index, adjacent cars differ") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [300, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [280,80], "size": [36,28]},
      "cars": [
        {"type": "compact", "pos": [50, 50], "angle": 0},
        {"type": "compact", "pos": [90, 50], "angle": 0},
        {"type": "compact", "pos": [130, 50], "angle": 0}
      ], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    REQUIRE(result.level.has_value());
    REQUIRE(result.level->cars.size() == 3);
    CHECK(result.level->cars[0].color != result.level->cars[1].color);
    CHECK(result.level->cars[1].color != result.level->cars[2].color);
    CHECK(result.level->cars[0].color == 0);
    CHECK(result.level->cars[1].color == 1);
    CHECK(result.level->cars[2].color == 2);
}

TEST_CASE("walls missing") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": walls: missing"));
}

TEST_CASE("walls[i] each side must be at least 4px") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [{"pos": [50, 50], "size": [3, 10]}]
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": walls[0].size: each side must be at least 4px"));
}

TEST_CASE("walls[i].angle defaults to 0 when absent") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [{"pos": [50, 50], "size": [10, 10]}]
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    REQUIRE(result.level.has_value());
    REQUIRE(result.level->walls.size() == 1);
    CHECK(result.level->walls[0].angle == doctest::Approx(0.0));
}

TEST_CASE("walls may overlap each other without error") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [],
      "walls": [{"pos": [50, 50], "size": [10, 10]}, {"pos": [52, 50], "size": [10, 10]}]
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    REQUIRE(result.level.has_value());
    CHECK(result.level->walls.size() == 2);
}

TEST_CASE("start must lie fully inside the field") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [-5,10], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": start: must lie fully inside the field"));
}

TEST_CASE("exit must lie fully inside the field") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [95,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": exit: must lie fully inside the field"));
}

TEST_CASE("start must not already be inside the exit") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [80,80], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": start: must not already be inside the exit"));
}

TEST_CASE("start must not overlap a parked car") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [50,50], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [{"type": "sedan", "pos": [50, 50], "angle": 0}], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": start: overlaps a parked car"));
}

TEST_CASE("start must not overlap a wall") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [50,50], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [{"pos": [50, 50], "size": [10, 10]}]
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": start: overlaps a wall"));
}

TEST_CASE("exit must not be overlapped by a parked car") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [{"type": "sedan", "pos": [80, 80], "angle": 0}], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": exit: overlapped by a parked car"));
}

TEST_CASE("exit must not be overlapped by a wall") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [{"pos": [80, 80], "size": [10, 10]}]
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": exit: overlapped by a wall"));
}

TEST_CASE("parked cars must not overlap each other") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [
        {"type": "sedan", "pos": [50, 50], "angle": 0},
        {"type": "sedan", "pos": [52, 50], "angle": 0}
      ], "walls": []
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": cars[1]: overlaps cars[0]"));
}

TEST_CASE("parked cars must not overlap a wall") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [{"type": "sedan", "pos": [50, 50], "angle": 0}],
      "walls": [{"pos": [50, 50], "size": [10, 10]}]
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": cars[0]: overlaps walls[0]"));
}

TEST_CASE("scoring is optional, defaults apply when absent") {
    const LevelLoadResult result = parseLevel(kValidJson, kFileName);
    REQUIRE(result.level.has_value());
    CHECK(result.level->scoring.startScore == 1000);
}

TEST_CASE("scoring fields may each be overridden individually") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [], "scoring": {"hitPenalty": 50}
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    REQUIRE(result.level.has_value());
    CHECK(result.level->scoring.startScore == 1000);
    CHECK(result.level->scoring.hitPenalty == 50);
    CHECK(result.level->scoring.secondPenalty == 5);
}

TEST_CASE("scoring.startScore must be greater than 0") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [], "scoring": {"startScore": 0}
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": scoring.startScore: out of range"));
}

TEST_CASE("scoring.hitPenalty must not be negative") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [], "scoring": {"hitPenalty": -1}
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": scoring.hitPenalty: out of range"));
}

TEST_CASE("scoring.secondPenalty must not be negative") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [], "scoring": {"secondPenalty": -1}
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": scoring.secondPenalty: out of range"));
}

TEST_CASE("scoring rejects an unknown field") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": [], "scoring": {"bogus": 1}
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK(hasErrorContaining(result.errors, kFileName + ": scoring.bogus: unknown field"));
}

TEST_CASE("a broken level still collects all of its other errors too") {
    const std::string json = R"({
      "formatVersion": 1, "name": "X", "size": [100, 100]
    })";
    const LevelLoadResult result = parseLevel(json, kFileName);
    CHECK_FALSE(result.level.has_value());
    CHECK(hasErrorContaining(result.errors, "parTime: missing"));
    CHECK(hasErrorContaining(result.errors, "start: missing"));
    CHECK(hasErrorContaining(result.errors, "exit: missing"));
    CHECK(hasErrorContaining(result.errors, "cars: missing"));
    CHECK(hasErrorContaining(result.errors, "walls: missing"));
}
