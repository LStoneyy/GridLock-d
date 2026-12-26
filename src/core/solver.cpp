#include "core/solver.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <vector>

#include "core/collision.hpp"
#include "core/vehicle.hpp"

namespace gridlock {

namespace {

constexpr double kPi = 3.14159265358979323846;

// Hybrid-A* tuning, see specs/05-level-pruefer.md.
constexpr double kArcLength = 3.0;        // rear-axle arc length per move, px
constexpr double kSampleStep = 1.0;       // max spacing between checked intermediate poses, px
constexpr double kCellSize = 2.0;         // state-grid position cell, px
constexpr double kAngleBinSize = 5.0 * kPi / 180.0;  // state-grid heading cell
constexpr int kAngleBins = 72;            // 360 / 5
constexpr double kDirectionChangeCost = 20.0;
constexpr double kSteerChangeCost = 2.0;
constexpr double kHeuristicCell = 2.0;    // heuristic grid resolution, px

// --- small geometry helpers -----------------------------------------------------------

Pose centreFromRear(const Pose& rear, double halfWheelbase) {
    const Vec2 heading{std::cos(rear.angle), std::sin(rear.angle)};
    return Pose{rear.pos + heading * halfWheelbase, rear.angle};
}

Pose rearFromCentre(const Pose& centre, double halfWheelbase) {
    const Vec2 heading{std::cos(centre.angle), std::sin(centre.angle)};
    return Pose{centre.pos - heading * halfWheelbase, centre.angle};
}

// Exact rear-axle displacement for a constant steer angle over a signed arc length
// (positive = forward), same closed-form geometry as core/vehicle.cpp's stepVehicle (there
// parameterized by speed*dt instead of an arc length directly).
Pose arcPose(const Pose& rear, double signedArcLength, double steerRad, double wheelbase) {
    const double angle0 = rear.angle;
    const Vec2 heading0{std::cos(angle0), std::sin(angle0)};
    if (std::fabs(steerRad) < 1e-12) {
        return Pose{rear.pos + heading0 * signedArcLength, angle0};
    }
    const double dTheta = (signedArcLength / wheelbase) * std::tan(steerRad);
    const double angle1Raw = angle0 + dTheta;
    Vec2 delta;
    if (std::fabs(dTheta) < 1e-9) {
        delta = heading0 * signedArcLength;
    } else {
        const double scale = signedArcLength / dTheta;
        delta = Vec2{
            scale * (std::sin(angle1Raw) - std::sin(angle0)),
            -scale * (std::cos(angle1Raw) - std::cos(angle0)),
        };
    }
    return Pose{rear.pos + delta, normalizeAngle(angle1Raw)};
}

Obb inflatedCarBox(const Pose& centre, double length, double width, double margin) {
    return Obb{centre.pos, Vec2{length / 2.0 + margin, width / 2.0 + margin}, centre.angle};
}

Obb carBoxAt(const Pose& centre, double length, double width) {
    return Obb{centre.pos, Vec2{length / 2.0, width / 2.0}, centre.angle};
}

// An obstacle plus its bounding-circle radius, precomputed once per solve() call so collides()
// below can cheaply reject most obstacles before running the full SAT test.
struct ObstacleWithRadius {
    Obstacle obstacle;
    Vec2 center;
    double radius;
};

std::vector<ObstacleWithRadius> withRadii(const std::vector<Obstacle>& obstacles) {
    std::vector<ObstacleWithRadius> out;
    out.reserve(obstacles.size());
    for (const Obstacle& o : obstacles) {
        out.push_back(ObstacleWithRadius{o, o.box.center, o.box.half.length()});
    }
    return out;
}

bool collides(const Obb& carBox, const std::vector<ObstacleWithRadius>& obstacles) {
    const double carRadius = carBox.half.length();
    for (const ObstacleWithRadius& o : obstacles) {
        if ((carBox.center - o.center).length() > carRadius + o.radius) {
            continue;  // bounding-circle prefilter: cannot possibly overlap
        }
        if (intersect(carBox, o.obstacle.box).overlap) {
            return true;
        }
    }
    return false;
}

double pointObbDistance(const Vec2& p, const Obb& box) {
    const Vec2 rel = p - box.center;
    const Vec2 axisX = Vec2{1.0, 0.0}.rotated(box.angle);
    const Vec2 axisY = Vec2{0.0, 1.0}.rotated(box.angle);
    const double lx = rel.dot(axisX);
    const double ly = rel.dot(axisY);
    const double cx = std::clamp(lx, -box.half.x, box.half.x);
    const double cy = std::clamp(ly, -box.half.y, box.half.y);
    const double dx = lx - cx;
    const double dy = ly - cy;
    return std::sqrt(dx * dx + dy * dy);
}

bool pointInObb(const Vec2& p, const Obb& box) {
    const Vec2 rel = p - box.center;
    const Vec2 axisX = Vec2{1.0, 0.0}.rotated(box.angle);
    const Vec2 axisY = Vec2{0.0, 1.0}.rotated(box.angle);
    return std::fabs(rel.dot(axisX)) <= box.half.x && std::fabs(rel.dot(axisY)) <= box.half.y;
}

// --- heuristic: Dijkstra distance to the exit on a 2D grid --------------------------------
//
// A cell is blocked only when the car is *certainly* unable to occupy it in any orientation:
// a disc of radius safeRadius (the largest one around the rear axle that fits inside the car,
// plus the search margin) centred on the cell touches an obstacle. Since that disc is always inside the
// car's rotated footprint regardless of heading, "disc touches obstacle" is a true collision
// for every orientation, so a cell is never wrongly marked blocked (the free space this grid
// sees is a superset of the true free space) -- which is what keeps the resulting distance a
// lower bound on the real remaining path length, together with the scale/allowance below.
struct HeuristicGrid {
    int nx = 1;
    int ny = 1;
    std::vector<double> dist;  // nx*ny, Dijkstra distance to the exit; infinity if unreachable
};

HeuristicGrid buildHeuristicGrid(const Level& level, const std::vector<ObstacleWithRadius>& obstacles,
                                  double safeRadius) {
    HeuristicGrid grid;
    grid.nx = std::max(1, static_cast<int>(std::ceil(level.size.x / kHeuristicCell)));
    grid.ny = std::max(1, static_cast<int>(std::ceil(level.size.y / kHeuristicCell)));
    const int n = grid.nx * grid.ny;
    grid.dist.assign(static_cast<std::size_t>(n), std::numeric_limits<double>::infinity());

    std::vector<bool> blocked(static_cast<std::size_t>(n), false);
    for (int iy = 0; iy < grid.ny; ++iy) {
        for (int ix = 0; ix < grid.nx; ++ix) {
            const Vec2 p{(ix + 0.5) * kHeuristicCell, (iy + 0.5) * kHeuristicCell};
            for (const ObstacleWithRadius& o : obstacles) {
                if ((p - o.center).length() > o.radius + safeRadius) continue;
                if (pointObbDistance(p, o.obstacle.box) < safeRadius) {
                    blocked[static_cast<std::size_t>(iy * grid.nx + ix)] = true;
                    break;
                }
            }
        }
    }

    using QEntry = std::pair<double, int>;
    std::priority_queue<QEntry, std::vector<QEntry>, std::greater<>> open;
    for (int iy = 0; iy < grid.ny; ++iy) {
        for (int ix = 0; ix < grid.nx; ++ix) {
            const int idx = iy * grid.nx + ix;
            if (blocked[static_cast<std::size_t>(idx)]) continue;
            const Vec2 p{(ix + 0.5) * kHeuristicCell, (iy + 0.5) * kHeuristicCell};
            // Seeded over the whole exit box: the goal condition (uninflated car fully inside
            // the exit) implies the rear axle is inside it too (the exit is convex and
            // contains every corner of the car, hence the whole car), so this seed region is
            // a superset of every truly valid end position -- required for admissibility.
            if (pointInObb(p, level.exit)) {
                grid.dist[static_cast<std::size_t>(idx)] = 0.0;
                open.push({0.0, idx});
            }
        }
    }

    constexpr int dx8[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    constexpr int dy8[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    const double orth = kHeuristicCell;
    const double diag = kHeuristicCell * std::sqrt(2.0);
    while (!open.empty()) {
        const auto [d, idx] = open.top();
        open.pop();
        if (d > grid.dist[static_cast<std::size_t>(idx)]) continue;
        const int ix = idx % grid.nx;
        const int iy = idx / grid.nx;
        for (int k = 0; k < 8; ++k) {
            const int nx2 = ix + dx8[k];
            const int ny2 = iy + dy8[k];
            if (nx2 < 0 || ny2 < 0 || nx2 >= grid.nx || ny2 >= grid.ny) continue;
            const int nidx = ny2 * grid.nx + nx2;
            if (blocked[static_cast<std::size_t>(nidx)]) continue;
            const double cost = (dx8[k] != 0 && dy8[k] != 0) ? diag : orth;
            const double nd = d + cost;
            if (nd < grid.dist[static_cast<std::size_t>(nidx)]) {
                grid.dist[static_cast<std::size_t>(nidx)] = nd;
                open.push({nd, nidx});
            }
        }
    }
    return grid;
}

double heuristicValue(const HeuristicGrid& grid, const Vec2& p) {
    int ix = static_cast<int>(std::floor(p.x / kHeuristicCell));
    int iy = static_cast<int>(std::floor(p.y / kHeuristicCell));
    ix = std::clamp(ix, 0, grid.nx - 1);
    iy = std::clamp(iy, 0, grid.ny - 1);
    const double d = grid.dist[static_cast<std::size_t>(iy * grid.nx + ix)];
    if (!std::isfinite(d)) return std::numeric_limits<double>::infinity();
    // Safety discount for the grid's own approximation of continuous space: kCosSafety
    // compensates for octile distance overestimating the true (any-angle) Euclidean distance
    // by up to ~8.2% (at 22.5 degrees off-axis; cos(22.5deg) is the exact worst-case scale that
    // keeps scaled-octile <= Euclidean in every direction), and the additive allowance covers
    // snapping the start/goal point to its cell center on both ends of the path.
    constexpr double kCosSafety = 0.9238795325112867;
    const double allowance = kHeuristicCell * std::sqrt(2.0);
    return std::max(0.0, d * kCosSafety - allowance);
}

// --- A* state --------------------------------------------------------------------------

int dirIndex(int direction) { return direction > 0 ? 0 : (direction < 0 ? 1 : 2); }

struct NodeRecord {
    bool valid = false;
    bool closed = false;
    bool isRoot = false;
    std::int64_t parentKey = -1;
    std::int8_t direction = 0;
    std::int8_t steerIdx = 0;
    Pose rearPose;
    double g = 0.0;
};

struct OpenEntry {
    double f;
    std::uint64_t order;
    std::int64_t key;
};

struct OpenEntryGreater {
    bool operator()(const OpenEntry& a, const OpenEntry& b) const {
        if (a.f != b.f) return a.f > b.f;
        return a.order > b.order;
    }
};

std::int64_t keyOf(const Pose& rearPose, int direction, int nx, int ny) {
    int ix = static_cast<int>(std::floor(rearPose.pos.x / kCellSize));
    int iy = static_cast<int>(std::floor(rearPose.pos.y / kCellSize));
    ix = std::clamp(ix, 0, nx - 1);
    iy = std::clamp(iy, 0, ny - 1);
    double a = normalizeAngle(rearPose.angle);
    if (a < 0.0) a += 2.0 * kPi;
    int ia = static_cast<int>(std::floor(a / kAngleBinSize));
    ia = std::clamp(ia, 0, kAngleBins - 1);
    const std::int64_t dIdx = dirIndex(direction);
    return ((dIdx * kAngleBins + ia) * static_cast<std::int64_t>(ny) + iy) * nx + ix;
}

std::vector<PathStep> reconstructPath(const std::vector<NodeRecord>& nodes, std::int64_t key, double halfWheelbase) {
    std::vector<PathStep> steps;
    std::int64_t k = key;
    while (!nodes[static_cast<std::size_t>(k)].isRoot) {
        const NodeRecord& rec = nodes[static_cast<std::size_t>(k)];
        steps.push_back(PathStep{rec.direction, rec.steerIdx, centreFromRear(rec.rearPose, halfWheelbase)});
        k = rec.parentKey;
    }
    std::reverse(steps.begin(), steps.end());
    return steps;
}

}  // namespace

SolveResult solve(const Level& level, const Pose& start, int startDirection, const SolverOptions& options) {
    SolveResult result;

    const VehicleParams params;  // the player always drives the default Sedan
    const double wheelbase = params.wheelbase;
    const double halfWheelbase = wheelbase / 2.0;
    const double margin = options.margin;

    const std::vector<ObstacleWithRadius> obstacles = withRadii(levelObstacles(level));

    // "Hat das Startauto rundum weniger als [margin] px Abstand, meldet der Pruefer das als
    // eigenen Fehler und sucht nicht weiter."
    if (collides(inflatedCarBox(start, params.length, params.width, margin), obstacles)) {
        result.status = SolveStatus::StartTooTight;
        return result;
    }

    // The grid is queried with the rear axle, which is closer to the car's back edge than to
    // its sides, so that shorter distance limits the disc.
    const double safeRadius = std::min(params.width / 2.0, params.length / 2.0 - halfWheelbase) + margin;
    const HeuristicGrid grid = buildHeuristicGrid(level, obstacles, safeRadius);

    const Pose startRear = rearFromCentre(start, halfWheelbase);
    const int stateNx = std::max(1, static_cast<int>(std::ceil(level.size.x / kCellSize)));
    const int stateNy = std::max(1, static_cast<int>(std::ceil(level.size.y / kCellSize)));

    const double startHeuristic = heuristicValue(grid, startRear.pos);
    if (!std::isfinite(startHeuristic)) {
        // The 2D heuristic grid already can't reach the exit from here: no need to search.
        result.status = SolveStatus::NotFound;
        return result;
    }

    const std::size_t nodeCount =
        static_cast<std::size_t>(3) * kAngleBins * static_cast<std::size_t>(stateNy) * static_cast<std::size_t>(stateNx);
    std::vector<NodeRecord> nodes(nodeCount);

    const std::int64_t rootKey = keyOf(startRear, startDirection, stateNx, stateNy);
    nodes[static_cast<std::size_t>(rootKey)] =
        NodeRecord{true, false, true, -1, 0, 0, startRear, 0.0};

    std::priority_queue<OpenEntry, std::vector<OpenEntry>, OpenEntryGreater> open;
    std::uint64_t orderCounter = 0;
    open.push(OpenEntry{startHeuristic, orderCounter++, rootKey});

    long expanded = 0;
    static constexpr int kDirections[2] = {1, -1};
    static constexpr int kSteers[3] = {-1, 0, 1};

    while (!open.empty()) {
        if (expanded >= options.maxExpanded) {
            result.status = SolveStatus::LimitReached;
            result.expanded = expanded;
            return result;
        }

        const OpenEntry entry = open.top();
        open.pop();
        if (nodes[static_cast<std::size_t>(entry.key)].closed) continue;

        nodes[static_cast<std::size_t>(entry.key)].closed = true;
        ++expanded;
        const std::int64_t currentKey = entry.key;
        const NodeRecord current = nodes[static_cast<std::size_t>(currentKey)];
        const int prevDir = current.isRoot ? startDirection : static_cast<int>(current.direction);
        const int prevSteer = current.isRoot ? 0 : static_cast<int>(current.steerIdx);

        for (int dSign : kDirections) {
            for (int steerIdx : kSteers) {
                const double steerRad = steerIdx * params.maxSteerAngle;
                bool blocked = false;
                bool goalHit = false;
                Pose goalCentre;
                double goalArcLen = 0.0;
                Pose lastRear = current.rearPose;

                const int samples = static_cast<int>(std::ceil(kArcLength / kSampleStep));
                for (int s = 1; s <= samples; ++s) {
                    const double arcLen = std::min(kArcLength, s * kSampleStep);
                    const Pose candidateRear = arcPose(current.rearPose, dSign * arcLen, steerRad, wheelbase);
                    const Pose candidateCentre = centreFromRear(candidateRear, halfWheelbase);
                    if (collides(inflatedCarBox(candidateCentre, params.length, params.width, margin), obstacles)) {
                        blocked = true;
                        break;
                    }
                    lastRear = candidateRear;
                    if (containsObb(level.exit, carBoxAt(candidateCentre, params.length, params.width))) {
                        goalHit = true;
                        goalCentre = candidateCentre;
                        goalArcLen = arcLen;
                        break;
                    }
                }
                if (blocked) continue;

                if (goalHit) {
                    result.status = SolveStatus::Found;
                    result.path = reconstructPath(nodes, currentKey, halfWheelbase);
                    result.path.push_back(PathStep{dSign, steerIdx, goalCentre});
                    result.length = static_cast<double>(result.path.size() - 1) * kArcLength + goalArcLen;
                    int changes = 0;
                    int runningPrevDir = startDirection;
                    for (const PathStep& step : result.path) {
                        if (runningPrevDir != 0 && step.direction != runningPrevDir) ++changes;
                        runningPrevDir = step.direction;
                    }
                    result.directionChanges = changes;
                    result.expanded = expanded;
                    return result;
                }

                const std::int64_t newKey = keyOf(lastRear, dSign, stateNx, stateNy);
                double stepCost = kArcLength;
                if (prevDir != 0 && dSign != prevDir) stepCost += kDirectionChangeCost;
                if (steerIdx != prevSteer) stepCost += kSteerChangeCost;
                const double newG = current.g + stepCost;

                NodeRecord& target = nodes[static_cast<std::size_t>(newKey)];
                if (!target.valid || newG < target.g - 1e-9) {
                    const double h = heuristicValue(grid, lastRear.pos);
                    if (!std::isfinite(h)) continue;  // heuristic grid says unreachable: prune
                    target.valid = true;
                    target.closed = false;
                    target.isRoot = false;
                    target.parentKey = currentKey;
                    target.direction = static_cast<std::int8_t>(dSign);
                    target.steerIdx = static_cast<std::int8_t>(steerIdx);
                    target.rearPose = lastRear;
                    target.g = newG;
                    open.push(OpenEntry{newG + h, orderCounter++, newKey});
                }
            }
        }
    }

    result.status = SolveStatus::NotFound;
    result.expanded = expanded;
    return result;
}

}  // namespace gridlock
