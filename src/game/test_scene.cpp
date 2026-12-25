#include "game/test_scene.hpp"

namespace gridlock {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;

// Obstacle ids: 0 is the shared boundary wall id (see boundaryWalls); the rest are assigned
// sequentially below as each obstacle is added.
constexpr int kBoundaryId = 0;
}  // namespace

TestScene buildTestScene() {
    TestScene scene;
    scene.fieldWidth = 320.0;
    scene.fieldHeight = 166.0;
    scene.boundaryObstacleId = kBoundaryId;

    int nextId = 1;

    // A row of perpendicular-parked sedans along the top of the field, one slot (the 4th of
    // 7) left empty to drive into.
    const VehicleDimensions parkedSize = dimensionsOf(VehicleType::Sedan);
    constexpr double kRowY = 24.0;
    constexpr double kSpotSpacing = 40.0;
    constexpr double kFirstSpotX = 30.0;
    constexpr int kEmptySpotIndex = 3;
    for (int spot = 0; spot < 7; ++spot) {
        if (spot == kEmptySpotIndex) {
            continue;
        }
        const double x = kFirstSpotX + spot * kSpotSpacing;
        // Parked perpendicular to the aisle: rotated 90 degrees, so its length runs vertically.
        scene.obstacles.push_back(Obstacle{
            nextId++,
            Obb{Vec2{x, kRowY}, Vec2{parkedSize.width / 2.0, parkedSize.length / 2.0}, kPi / 2.0},
        });
    }

    // One car parked at an angle, off to the side.
    const VehicleDimensions angledSize = dimensionsOf(VehicleType::Compact);
    scene.obstacles.push_back(Obstacle{
        nextId++,
        Obb{Vec2{250.0, 120.0}, Vec2{angledSize.length / 2.0, angledSize.width / 2.0}, 20.0 * kDeg},
    });

    // One freestanding wall, roughly in the middle of the open area.
    scene.obstacles.push_back(Obstacle{
        nextId++,
        Obb{Vec2{160.0, 100.0}, Vec2{30.0, 4.0}, 0.0},
    });

    // The playfield boundary, outside [0, fieldWidth] x [0, fieldHeight].
    const std::vector<Obstacle> walls = boundaryWalls(scene.fieldWidth, scene.fieldHeight, kBoundaryId);
    scene.obstacles.insert(scene.obstacles.end(), walls.begin(), walls.end());

    // Player: a sedan, starting in the open area below the parked row, clear of everything.
    scene.playerParams = VehicleParams{};
    scene.playerStart = Pose{Vec2{40.0, 140.0}, 0.0};

    return scene;
}

}  // namespace gridlock
