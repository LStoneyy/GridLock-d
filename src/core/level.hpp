#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/collision.hpp"
#include "core/math.hpp"
#include "core/scoring.hpp"
#include "core/simulation.hpp"
#include "core/vehicle.hpp"

namespace gridlock {

// One parked (static) car in a level; placed as an Obstacle with its VehicleType's dimensions
// (see core/vehicle.hpp's dimensionsOf). color indexes into the game's palette
// (0-5); see parseLevel for the default when a level omits it.
struct ParkedCar {
    VehicleType type = VehicleType::Sedan;
    Pose pose;
    int color = 0;
};

// A playable level, already fully validated (see parseLevel). All geometry is in level-local
// coordinates: origin at the top-left corner of the level's own size, same (world) units as
// core/math.hpp; see core/viewport.hpp's kPixelsPerUnit for the canvas-pixel scale. Angles are
// radians (the JSON format stores degrees; parseLevel converts).
struct Level {
    // The file name without its ".json" extension, e.g. "001-first-exit".
    std::string id;
    // The leading number in the file name, e.g. 1 for "001-first-exit.json". Only used for
    // sorting; the position actually shown to the player is the level's index in the loaded,
    // sorted list (see level_repo.hpp).
    int number = 0;
    std::string name;
    Vec2 size;
    double parTime = 0.0;
    Pose start;
    Obb exit;
    std::vector<ParkedCar> cars;
    std::vector<Obb> walls;
    ScoringRules scoring;
};

// Result of parseLevel: level is set only when the file is fully valid (errors is then
// empty); otherwise level is std::nullopt and errors lists every problem found, each already
// formatted as "<fileName>: <field path>: <reason>" (or "<fileName>: <reason>" for a problem
// with no single field, such as malformed JSON or an invalid file name).
struct LevelLoadResult {
    std::optional<Level> level;
    std::vector<std::string> errors;
};

// Parses and fully validates one level file's content. fileName is used only for the file
// name pattern/number check and to prefix error messages; it is not read from disk (callers,
// e.g. level_repo.cpp, read the file themselves). Never throws: a malformed/invalid file
// yields LevelLoadResult::level == std::nullopt plus a non-empty errors list instead.
LevelLoadResult parseLevel(std::string_view json, std::string_view fileName);

// Shared id of a level's boundary walls in levelObstacles's result (see core/collision.hpp's
// boundaryWalls); matches the TestScene/phase-2 convention of 0 for "the surrounding wall".
inline constexpr int kBoundaryObstacleId = 0;

// Builds the full obstacle list for one level: the four boundary walls (shared id
// kBoundaryObstacleId), then one obstacle per parked car, then one per wall, with ids
// assigned sequentially from 1 up in that order.
std::vector<Obstacle> levelObstacles(const Level& level);

// Convenience: a Simulation for level, with the player's (Sedan) VehicleParams, this level's
// obstacles (see levelObstacles) and its start pose.
Simulation makeSimulation(const Level& level);

}  // namespace gridlock
